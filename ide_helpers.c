/*
 * drivers/ide/ide_helpers.c	Version 0.1		Mar 08, 2005
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 */



#include "io.h"
#include "os.h"
#include "ide.h"
#include "diag.h"




/*
 * ide_wait
 *
 */
void ide_wait (void) {
	__asm__ volatile("nop\n\t"
				"nop\n\t"
				"nop\n\t"
				"nop\n\t"
				"nop\n\t"
				"nop\n\t");
}






/*
 * select_drive
 *
 * Select a drive (master or slave) on an IDE controller
 */
void select_drive (struct ata_disk *disk) {

	outportb(ata_controller[disk->controller].io_base + DRIVE_HEAD_REG, disk->drive);

	ide_wait();

}






/*
 * drive_busy
 *
 * Returns 1 if drive is busy
 */
u32 drive_busy (struct ata_disk *disk) {

	int i;


	select_drive(disk);

	for (i = 1 ; i <= WAIT_TIMEOUT ; i++) {
		if (!(inportb(ata_controller[disk->controller].io_base + STATUS_REG) & BUSY_STAT))
			return 0;
	}

	return 1;

}






/*
 * data_ready
 *
 * Returns 1 if data can be transferred
 */
u32 data_ready (struct ata_disk *disk) {

	int i;

	select_drive(disk);

	for (i = 1 ; i <= WAIT_TIMEOUT ; i++) {
		if ((inportb(ata_controller[disk->controller].io_base + STATUS_REG) & (DRQ_STAT |BUSY_STAT)) == DRQ_STAT)
			return 1;
	}

	return 0;

}






/*
 * drive_error
 *
 * Returns 1 if error register is valid
 */
u8 drive_error (struct ata_disk *disk) {

	select_drive(disk);

	if (inportb(ata_controller[disk->controller].io_base + STATUS_REG) & ERR_STAT)
		return 1;
	else
		return 0;

}






/*
 * hd_log_to_chs
 *
 * Converts a logical sector number into a cylinder/head/sector triplet
 * This is only used for hard drives that doesn't know about LBA
 *
 * INPUT:   - disk : IDE hard disk drive
 *          - log  : logical sector to convert
 *          - chs  : where the result will be stored
 *
 */
void hd_log_to_chs (struct ata_disk *disk, int log, struct chs_t *chs) {

	u32 tmp;


	tmp = disk->sectors * disk->heads;

	chs->cylinder = log / tmp;

	tmp = log / disk->sectors;

	chs->head   = tmp % disk->heads;
	chs->sector = 1 + (log % disk->sectors);

}










/*
 * ide_send_command
 *
 */
void ide_send_command (struct ata_disk *disk, int sector, int nrsectors) {
	/* (not written yet) */
	(void)disk;
	(void)sector;
	(void)nrsectors;
}
