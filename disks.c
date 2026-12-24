//              ---- disks.c ----
// this source code (making up part of the ide driver)
// is copyright 2008 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "ide.h"

// Our ids for the disks say where they are. (VFS finds their partitions)
#define DISK_ID(controller, drive) (((controller) << 8) | (drive))

#define HARD_DISK 0x02
#define SECTOR 512
#define READ_TRIES 100

// (NULL: there isn't one)
static struct ata_disk *find(u32 id){
	size_t controller = id >> 8, drive = id & 0xFF;
	if(controller >= a_system->controller_c || drive > SLAVE){
		return NULL;
	}
	struct ata_disk *disk = &a_system->controller[controller]->drive[drive];
	return (disk->type == HARD_DISK && disk->capacity > 0) ? disk : NULL;
}

// Tell VFS about them all (or just count them, if it's NULL)
static size_t each_disk(const cap_id *vfs){
	size_t count = 0;
	for(size_t c = 0; c < a_system->controller_c; c++){
		for(size_t d = MASTER; d <= SLAVE; d++){
			const struct ata_disk *disk = find(DISK_ID(c, d));
			if(disk == NULL){
				continue;
			}
			count++;
			const vfs_disk_register vdr = {
				.header = { VFS_DISK_REGISTER, sizeof(vdr) - sizeof(vfs_packet) },
				.localid = DISK_ID(c, d),
				.block_size = SECTOR,
				.blocks = disk->capacity,
				.readable = true,
				.writable = false, // (not yet)
			};
			if(vfs != NULL && !ipc_reply(*vfs, (void *)&vdr, sizeof(vdr), NULL, 0)){
				printf("IDE: couldn't talk to VFS\n");
			}
		}
	}
	return count;
}

size_t disks_count(void){
	return each_disk(NULL);
}

void disks_register(cap_id vfs){
	each_disk(&vfs);
}

// (Not with interrupts, as NPM's kernel doesn't have them for us)
static bool read_sector(struct ata_disk *disk, u64 sector, char *to){
	u16 base = a_system->controller[disk->controller]->io_base;
	if(drive_busy(disk) || !drive_ready(disk)){
		return false;
	}
	outportb(base + NRSECT_REG, 1);
	if(disk->capabilities & (LBA_28 | LBA_48)){
		if(sector >> 28){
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

// (An FS driver only has a cap for us if VFS gave it one)
void disks_read(cap_id from, const vfs_disk_read *vdr){
	static union {
		vfs_disk_read_reply reply;
		char data[sizeof(vfs_disk_read_reply) + VFS_DISK_READ_MAX];
	} r;
	struct ata_disk *disk = find(vdr->localid);
	u32 count = vdr->count;
	if(disk == NULL || count > VFS_DISK_READ_MAX / SECTOR || vdr->block >= disk->capacity || count > disk->capacity - vdr->block){
		count = 0;
	}
	for(u32 i = 0; i < count; i++){
		if(!read_sector(disk, vdr->block + i, &r.reply.data[i * SECTOR])){
			count = 0;
		}
	}
	size_t size = sizeof(r.reply) + count * SECTOR;
	r.reply.header = (vfs_packet){ VFS_DISK_READ, size - sizeof(vfs_packet) };
	r.reply.localid = vdr->localid;
	r.reply.uid = vdr->uid;
	r.reply.count = count;
	if(!ipc_reply(from, &r, size, NULL, 0)){
		printf("IDE: couldn't answer a read\n");
	}
}
