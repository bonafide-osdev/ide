//              ---- cd.c ----
// this source code (making up part of the ide driver)
// is copyright 2008 ScottNZ LTD, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

// CD and DVD drives. They're sent SCSI's commands, in packets. Discs come and go, so the drives are
// asked about that every couple of seconds

#include "ide.h"

#define PACKET 0xA0 // (ATA's command for sending one)
#define PACKET_SIZE 12
#define TIME 1000 // how long a drive has to answer (in 100ths of a second). It could have to spin the disc up

// SCSI's commands
#define TEST_READY 0x00
#define REQUEST_SENSE 0x03
#define READ_CAPACITY 0x25
#define READ_10 0x28

// What went wrong with the last one
#define SENSE_NOT_READY 0x2 // (there's no disc, or it's still looking at it)
#define SENSE_ATTENTION 0x6 // it could be another disc now

// Wait until it isn't busy. Returns its status, or BUSY_STAT if it still is
static u8 wait_status(u16 base){
	u64 start, now;
	for(int i = 0; i < 4; i++){
		inportb(base + STATUS_REG); // (it takes 400ns to say that it's busy)
	}
	get_time(&start);
	do{
		for(int i = 0; i < 1000; i++){
			const u8 status = inportb(base + STATUS_REG);
			if(!(status & BUSY_STAT)){
				return status;
			}
		}
		yield();
		get_time(&now);
	}while(now - start < TIME);
	return BUSY_STAT;
}

// Send a drive a command, and get what it says. Returns how much that was, or -1 if it didn't work
static int send_packet(const struct ata_disk *disk, const u8 packet[PACKET_SIZE], void *to, size_t max){
	const u16 base = a_system->controller[disk->controller]->io_base;
	outportb(base + DRIVE_HEAD_REG, disk->drive);
	if(wait_status(base) & (BUSY_STAT | DRQ_STAT)){
		return -1;
	}
	outportb(base + FEATURES_REG, 0); // (we read it ourselves: no DMA)
	outportb(base + CYL_LSB_REG, CD_SECTOR & 0xFF); // the most that it should give us at once
	outportb(base + CYL_MSB_REG, CD_SECTOR >> 8);
	outportb(base + CMD_REG, PACKET);
	u8 status = wait_status(base);
	if((status & (BUSY_STAT | ERR_STAT | DRQ_STAT)) != DRQ_STAT){
		return -1;
	}
	for(size_t i = 0; i < PACKET_SIZE; i += 2){
		outportw(base + DATA_REG, packet[i] | packet[i + 1] << 8);
	}
	size_t done = 0;
	while(((status = wait_status(base)) & (BUSY_STAT | ERR_STAT | DRQ_STAT)) == DRQ_STAT){
		const size_t count = inportb(base + CYL_LSB_REG) | inportb(base + CYL_MSB_REG) << 8;
		if(count == 0){
			return -1;
		}
		for(size_t i = 0; i < count; i += 2){ // (all of it has to be read, even if it isn't wanted)
			const u16 data = inportw(base + DATA_REG);
			for(size_t b = 0; b < 2 && i + b < count; b++, done++){
				if(done < max){
					((u8 *)to)[done] = data >> (b * 8);
				}
			}
		}
	}
	if(status & (BUSY_STAT | ERR_STAT)){
		return -1;
	}
	return (done < max) ? done : max;
}

// Why didn't that work ? (0: we don't know)
static u8 get_sense(const struct ata_disk *disk){
	u8 sense[18];
	const u8 packet[PACKET_SIZE] = { REQUEST_SENSE, [4] = sizeof(sense) };
	return (send_packet(disk, packet, sense, sizeof(sense)) > 2) ? sense[2] & 0xF : 0;
}

static u32 big_endian(const u8 *from){
	return (u32)from[0] << 24 | from[1] << 16 | from[2] << 8 | from[3];
}

// What went wrong could be that there's no disc now, or another one
static void check_gone(struct ata_disk *disk, u8 sense){
	if(disk->capacity > 0 && (sense == SENSE_NOT_READY || sense == SENSE_ATTENTION)){
		disk->capacity = 0;
		disks_changed(disk);
	}
}

void cd_check(struct ata_disk *disk){
	const u8 test[PACKET_SIZE] = { TEST_READY }, get_capacity[PACKET_SIZE] = { READ_CAPACITY };
	u8 capacity[8]; // (the last sector, and how big they are)
	if(send_packet(disk, test, NULL, 0) < 0){
		check_gone(disk, get_sense(disk));
		return;
	}
	if(disk->capacity > 0){
		return; // (it's the same one)
	}
	if(send_packet(disk, get_capacity, capacity, sizeof(capacity)) != sizeof(capacity)){
		get_sense(disk);
		return;
	}
	const u32 last = big_endian(capacity), size = big_endian(capacity + 4);
	if(size == CD_SECTOR && last > 0 && last != 0xFFFFFFFF){
		disk->capacity = (u64)last + 1;
		disks_changed(disk);
	}
}

bool cd_read(struct ata_disk *disk, u32 sector, u32 count, void *to){
	const u8 packet[PACKET_SIZE] = { READ_10, 0, sector >> 24, sector >> 16, sector >> 8, sector, 0, count >> 8, count };
	const int size = count * CD_SECTOR;
	for(int tries = 0; tries < 3 && disk->capacity > 0; tries++){ // (they can be scratched)
		if(send_packet(disk, packet, to, size) == size){
			return true;
		}
		check_gone(disk, get_sense(disk));
	}
	printf("IDE: couldn't read a CD's sector %u\n", (unsigned)sector);
	return false;
}
