//              ---- disks.c ----
// this source code (making up part of the ide driver)
// is copyright 2008 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "ide.h"

// What VFS gets to know about: each partition is a disk. Our ids for them say which
#define DISK_ID(controller, drive, partition) (((controller) << 16) | ((drive) << 8) | (partition))

#define SECTOR 512
#define READ_TRIES 100

// (NULL: there isn't one)
static const struct partition_t *find(u32 id, struct ata_disk **disk){
	size_t controller = id >> 16, drive = (id >> 8) & 0xFF, partition = id & 0xFF;
	if(controller >= a_system->controller_c || drive > SLAVE){
		return NULL;
	}
	*disk = &a_system->controller[controller]->drive[drive];
	if(partition >= (*disk)->partition_c || (*disk)->partition[partition].size == 0){
		return NULL;
	}
	return &(*disk)->partition[partition];
}

// Tell VFS about them all (or just count them, if it's NULL)
static size_t each_disk(const cap_id *vfs){
	size_t count = 0;
	for(size_t c = 0; c < a_system->controller_c; c++){
		for(size_t d = MASTER; d <= SLAVE; d++){
			for(size_t p = 0; p < a_system->controller[c]->drive[d].partition_c; p++){
				struct ata_disk *disk;
				const struct partition_t *part = find(DISK_ID(c, d, p), &disk);
				if(part == NULL){
					continue;
				}
				count++;
				const vfs_disk_register vdr = {
					.header = { VFS_DISK_REGISTER, sizeof(vdr) - sizeof(vfs_packet) },
					.localid = DISK_ID(c, d, p),
					.block_size = SECTOR,
					.blocks = part->size,
					.readable = true,
					.writable = false, // (not yet)
				};
				if(vfs != NULL && !ipc_reply(*vfs, (void *)&vdr, sizeof(vdr), NULL, 0)){
					printf("IDE: couldn't talk to VFS\n");
				}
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
static bool read_sector(struct ata_disk *disk, u32 sector, char *to){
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
		outportb(base + DRIVE_HEAD_REG, (sector >> 24) | 0x40 | disk->drive);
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
	struct ata_disk *disk;
	const struct partition_t *part = find(vdr->localid, &disk);
	u32 count = vdr->count;
	if(part == NULL || count > VFS_DISK_READ_MAX / SECTOR || vdr->block >= part->size || count > part->size - vdr->block){
		count = 0;
	}
	for(u32 i = 0; i < count; i++){
		if(!read_sector(disk, part->begin + (u32)vdr->block + i, &r.reply.data[i * SECTOR])){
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
