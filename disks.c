//              ---- disks.c ----
// this source code (making up part of the ide driver)
// is copyright 2008 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include <pthread.h>
#include "extra/threads.h"
#include "ide.h"

// Our ids for the disks say where they are. (VFS finds their partitions)
#define DISK_ID(controller, drive) (((controller) << 8) | (drive))

#define HARD_DISK 0x02
#define SECTOR 512
#define READ_TRIES 100

// (NULL: there isn't one, or a disc in it)
static struct ata_disk *find(u32 id){
	size_t controller = id >> 8, drive = id & 0xFF;
	if(controller >= a_system->controller_c || drive > SLAVE){
		return NULL;
	}
	struct ata_disk *disk = &a_system->controller[controller]->drive[drive];
	return ((disk->type == HARD_DISK || disk->type == CD_DRIVE) && disk->capacity > 0) ? disk : NULL;
}

static u32 sector_size(const struct ata_disk *disk){
	return (disk->type == CD_DRIVE) ? CD_SECTOR : SECTOR;
}

static cap_id vfs = { 0 }; // (once it has us)

static void tell_vfs(const void *what, size_t size){
	if(vfs.id != 0 && !ipc_reply(vfs, (void *)what, size, NULL, 0)){
		printf("IDE: couldn't talk to VFS\n");
	}
}

static void register_disk(const struct ata_disk *disk, u32 id){
	const vfs_disk_register vdr = {
		.header = { VFS_DISK_REGISTER, sizeof(vdr) - sizeof(vfs_packet) },
		.localid = id,
		.block_size = sector_size(disk),
		.blocks = disk->capacity,
		.readable = true,
		.writable = (disk->type == HARD_DISK),
	};
	tell_vfs(&vdr, sizeof(vdr));
}

// (Not with interrupts, as NPM's kernel doesn't have them for us)

// Tell a drive which sectors the next command is for
static bool set_sectors(struct ata_disk *disk, u64 sector, u32 count){
	u16 base = a_system->controller[disk->controller]->io_base;
	if(drive_busy(disk) || !drive_ready(disk)){
		return false;
	}
	outportb(base + NRSECT_REG, count);
	if(disk->capabilities & (LBA_28 | LBA_48)){
		if((sector + count - 1) >> 28){
			printf("IDE: LBA_48 not supported yet\n");
			return false;
		}
		outportb(base + SECTOR_REG, sector & 0xFF);
		outportb(base + CYL_LSB_REG, (sector >> 8) & 0xFF);
		outportb(base + CYL_MSB_REG, (sector >> 16) & 0xFF);
		outportb(base + DRIVE_HEAD_REG, ((sector >> 24) & 0xF) | 0x40 | disk->drive);
	}else{
		if(disk->sectors == 0 || disk->heads == 0){
			return false;
		}
		struct chs_t chs;
		hd_log_to_chs(disk, sector, &chs);
		outportb(base + SECTOR_REG, chs.sector);
		outportb(base + CYL_LSB_REG, chs.cylinder & 0xFF);
		outportb(base + CYL_MSB_REG, chs.cylinder >> 8);
		outportb(base + DRIVE_HEAD_REG, chs.head | disk->drive);
	}
	return true;
}

static bool read_sector(struct ata_disk *disk, u64 sector, char *to){
	u16 base = a_system->controller[disk->controller]->io_base;
	if(!set_sectors(disk, sector, 1)){
		return false;
	}
	outportb(base + CMD_REG, WIN_READ);
	ide_wait();
	for(int i = 0; i < READ_TRIES; i++){
		if(data_ready(disk)){
			for(size_t w = 0; w < SECTOR; w += sizeof(u16)){
				u16 data = inportw(base + DATA_REG);
				memcpy(&to[w], &data, sizeof(data));
			}
			return true;
		}
		if(!drive_busy(disk) && drive_error(disk)){
			break;
		}
		yield();
	}
	printf("IDE: couldn't read sector %u\n", (unsigned)sector);
	return false;
}

// Wait until a drive isn't busy, and (ready) it wants data. This only looks: other registers can't be
// written to while it's doing something. time is in 100ths of a second
static bool wait_for(const struct ata_disk *disk, bool ready, u32 time){
	u16 base = a_system->controller[disk->controller]->io_base;
	u64 start, now;
	for(int i = 0; i < 4; i++){
		inportb(base + STATUS_REG); // (it takes 400ns to say that it's busy)
	}
	get_time(&start);
	do{
		for(int i = 0; i < 1000; i++){
			u8 status = inportb(base + STATUS_REG);
			if(status & BUSY_STAT){
				continue;
			}
			if(status & (ERR_STAT | WRERR_STAT)){
				return false;
			}
			if(!ready || (status & DRQ_STAT)){
				return true;
			}
		}
		yield();
		get_time(&now);
	}while(now - start < time);
	return false;
}

#define WRITE_TIME 1000 // (it could be asleep)
#define FLUSH_TIME 3000

static bool write_sectors(struct ata_disk *disk, u64 sector, u32 count, const char *from){
	u16 base = a_system->controller[disk->controller]->io_base;
	if(!set_sectors(disk, sector, count)){
		return false;
	}
	disk->changed = true;
	outportb(base + CMD_REG, WIN_WRITE);
	bool ok = true;
	for(size_t at = 0; ok && at < count * SECTOR; at += SECTOR){
		ok = wait_for(disk, true, WRITE_TIME);
		for(size_t w = 0; ok && w < SECTOR; w += sizeof(u16)){
			u16 data;
			memcpy(&data, &from[at + w], sizeof(data));
			outportw(base + DATA_REG, data);
		}
	}
	if(!ok || !wait_for(disk, false, WRITE_TIME)){
		printf("IDE: couldn't write to sector %u\n", (unsigned)sector);
		return false;
	}
	return true;
}

// A drive can keep what's written in its own memory for a while. Have it write that
static void flush(struct ata_disk *disk){
	if(!disk->changed){
		return;
	}
	disk->changed = false;
	if(!(disk->capabilities & HAS_FLUSH)){
		return; // (it's old, so it shouldn't do that)
	}
	bool ok = !drive_busy(disk) && drive_ready(disk);
	if(ok){
		outportb(a_system->controller[disk->controller]->io_base + CMD_REG, WIN_FLUSH);
		ok = wait_for(disk, false, FLUSH_TIME);
	}
	if(!ok){
		printf("IDE: couldn't flush a disk\n");
		disk->sync_failed = true;
	}
}

static void flush_all(void){
	for(size_t c = 0; c < a_system->controller_c; c++){
		flush(&a_system->controller[c]->drive[MASTER]);
		flush(&a_system->controller[c]->drive[SLAVE]);
	}
}

static pthread_mutex_t lock; // (for the drives)
static bool flushing = false; // is there a thread that does ? (If not, it's done for each write)

#define THREAD_STACK 0x4000

// It takes a while, so it isn't done for each write
static void flusher(void *param){
	(void)param;
	while(thread_sleep(1000)){
		pthread_mutex_lock(&lock);
		flush_all();
		pthread_mutex_unlock(&lock);
	}
	printf("IDE: can't wait, so each write is flushed\n");
	pthread_mutex_lock(&lock);
	flushing = false;
	flush_all();
	pthread_mutex_unlock(&lock);
}

bool disks_init(void){
	return pthread_mutex_init(&lock, NULL) == 0;
}

void disks_changed(struct ata_disk *disk){
	const u32 id = DISK_ID(disk->controller, disk == &a_system->controller[disk->controller]->drive[SLAVE] ? SLAVE : MASTER);
	if(disk->capacity > 0){
		printf("IDE: there's a disc in drive 0x%x (%u KiB)\n", (unsigned)id, (unsigned)disk->capacity * (CD_SECTOR / 1024));
		register_disk(disk, id);
		return;
	}
	printf("IDE: the disc in drive 0x%x is gone\n", (unsigned)id);
	const vfs_disk_gone vdg = { .header = { VFS_DISK_GONE, sizeof(vdg) - sizeof(vfs_packet) }, .localid = id };
	tell_vfs(&vdg, sizeof(vdg));
}

static size_t count_type(u8 type){
	size_t count = 0;
	for(size_t c = 0; c < a_system->controller_c; c++){
		for(size_t d = MASTER; d <= SLAVE; d++){
			count += (a_system->controller[c]->drive[d].type == type);
		}
	}
	return count;
}

size_t disks_count(void){
	return count_type(HARD_DISK) + count_type(CD_DRIVE);
}

static void check_discs(void){
	pthread_mutex_lock(&lock);
	for(size_t c = 0; c < a_system->controller_c; c++){
		for(size_t d = MASTER; d <= SLAVE; d++){
			struct ata_disk *disk = &a_system->controller[c]->drive[d];
			if(disk->type == CD_DRIVE){
				cd_check(disk);
			}
		}
	}
	pthread_mutex_unlock(&lock);
}

static void disc_checker(void *param){
	(void)param;
	do{
		check_discs();
	}while(thread_sleep(2000));
}

void disks_register(cap_id engine){
	if(vfs.id != 0){
		return;
	}
	vfs = engine;
	for(size_t c = 0; c < a_system->controller_c; c++){
		for(size_t d = MASTER; d <= SLAVE; d++){
			const struct ata_disk *disk = find(DISK_ID(c, d));
			if(disk != NULL && disk->type == HARD_DISK){
				register_disk(disk, DISK_ID(c, d));
			}
		}
	}
	if(count_type(CD_DRIVE) > 0 && create_thread(disc_checker, NULL, THREAD_STACK).id == 0){
		check_discs(); // (only what's there now)
	}
}

// Does it have all of these ?
static bool has_sectors(const struct ata_disk *disk, u64 sector, u32 count){
	return disk != NULL && count <= VFS_DISK_READ_MAX / sector_size(disk) && sector < disk->capacity && count <= disk->capacity - sector;
}

// (An FS driver only has a cap for us if VFS gave it one)
void disks_read(cap_id from, const vfs_disk_read *vdr){
	static union {
		vfs_disk_read_reply reply;
		char data[sizeof(vfs_disk_read_reply) + VFS_DISK_READ_MAX];
	} r;
	u32 count = vdr->count;
	pthread_mutex_lock(&lock);
	struct ata_disk *disk = find(vdr->localid);
	const u32 each = (disk != NULL) ? sector_size(disk) : 0;
	if(!has_sectors(disk, vdr->block, count)){
		count = 0;
	}else if(disk->type == CD_DRIVE){
		count = cd_read(disk, vdr->block, count, r.reply.data) ? count : 0;
	}
	for(u32 i = 0; i < count && disk->type == HARD_DISK; i++){
		if(!read_sector(disk, vdr->block + i, &r.reply.data[i * SECTOR])){
			count = 0;
		}
	}
	pthread_mutex_unlock(&lock);
	size_t size = sizeof(r.reply) + count * each;
	r.reply.header = (vfs_packet){ VFS_DISK_READ, size - sizeof(vfs_packet) };
	r.reply.localid = vdr->localid;
	r.reply.uid = vdr->uid;
	r.reply.count = count;
	if(!ipc_reply(from, &r, size, NULL, 0)){
		printf("IDE: couldn't answer a read\n");
	}
}

// Say how much of something that isn't a read has been done
static void answer(cap_id from, u32 type, u32 localid, u32 uid, u32 count){
	const vfs_disk_read_reply reply = {
		.header = { type, sizeof(reply) - sizeof(vfs_packet) },
		.localid = localid,
		.uid = uid,
		.count = count,
	};
	if(!ipc_reply(from, (void *)&reply, sizeof(reply), NULL, 0)){
		printf("IDE: couldn't answer an FS driver\n");
	}
}

void disks_write(cap_id from, const vfs_disk_write *vdw){
	static bool tried = false; // (to have a thread for flushing)
	struct ata_disk *disk = find(vdw->localid);
	bool ok = vdw->count > 0 && disk != NULL && disk->type == HARD_DISK && has_sectors(disk, vdw->block, vdw->count);
	if(ok){
		pthread_mutex_lock(&lock);
		if(!tried){
			tried = true;
			flushing = (create_thread(flusher, NULL, THREAD_STACK).id != 0);
		}
		ok = write_sectors(disk, vdw->block, vdw->count, vdw->data);
		if(!flushing){
			flush(disk);
		}
		pthread_mutex_unlock(&lock);
	}
	answer(from, VFS_DISK_WRITE, vdw->localid, vdw->uid, ok ? vdw->count : 0);
}

void disks_sync(cap_id from, const vfs_disk_sync *vds){
	struct ata_disk *disk = find(vds->localid);
	bool ok = false;
	if(disk != NULL){
		pthread_mutex_lock(&lock);
		flush(disk);
		ok = !disk->sync_failed;
		disk->sync_failed = false;
		pthread_mutex_unlock(&lock);
	}
	answer(from, VFS_DISK_SYNC, vds->localid, vds->uid, ok ? 1 : 0);
}
