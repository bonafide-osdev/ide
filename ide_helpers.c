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
 * drive_ready
 *
 * Returns 1 if drive is ready to receive commands
 */
u32 drive_ready (struct ata_disk *disk) {

	int i;

	select_drive(disk);

	for (i = 1 ; i <= WAIT_TIMEOUT ; i++) {
		if (inportb(ata_controller[disk->controller].io_base + STATUS_REG) & (READY_STAT))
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
void ide_send_command (struct ata_disk *disk, int cmd, unsigned long long sector, int nrsectors) {

	u16							base = ata_controller[disk->controller].io_base;
	struct ata_controller_t	*controller;


	#ifdef DEBUG_IDE_SEND_COMMAND
		printf_bochs("ide_send_command: cmd=%i, sector=0x%x%08x nrsectors=%i\n",
						cmd, (unsigned)(sector >> 32), (unsigned)(sector & 0xffffffff), nrsectors);
	#endif

	controller = &ata_controller[disk->controller];

	select_drive(disk);

	if ((!drive_busy(disk)) && drive_ready(disk)) {

		/* (an LBA48 drive takes LBA28 commands too, for the sectors they reach) */
		if ((disk->capabilities & LBA_48) && (sector >> 28)) {
			printf_bochs("ide_send_command: LBA_48 not supported yet\n");
		}
		else if (disk->capabilities & (LBA_28 | LBA_48)) {
			#ifdef DEBUG_IDE_SEND_COMMAND
				printf_bochs("ide_send_command: using LBA_28 (0x%x 0x%x 0x%x 0x%x)\n",
								(unsigned)(sector & 0xff), (unsigned)((sector >> 8) & 0xff),
								(unsigned)((sector >> 16)  & 0xff), (unsigned)(((sector >> 24)  & 0x0f) | 0x40 | disk->drive));
			#endif
			outportb(base + NRSECT_REG, nrsectors);
			outportb(base + SECTOR_REG, sector & 0xff);
			outportb(base + CYL_LSB_REG, (sector >> 8) & 0xff);
			outportb(base + CYL_MSB_REG, (sector >> 16)  & 0xff);
			outportb(base + DRIVE_HEAD_REG, ((sector >> 24)  & 0x0f) | 0x40 | disk->drive);
		}
		else {
			#ifdef DEBUG_IDE_SEND_COMMAND
				printf_bochs("ide_send_command: using CHS (not supported yet)\n");
			#endif
		}

		#ifdef DEBUG_IDE_SEND_COMMAND
			printf_bochs("ide_send_command: sending command (status=0x%x)\n", (unsigned)inportb(base + STATUS_REG));
		#endif

		switch (cmd) {

			case CMD_READ:
				grab_lock(&controller->controller_lock);
				controller->handler = &CMD_READ_handler;
				release_lock(&controller->controller_lock);
				outportb(base + CMD_REG, WIN_READ);
				break;


			default:
				printf_bochs("ide_send_command: Unknown command (%i)\n", cmd);
				break;

		}

	}
	else {
		#ifdef DEBUG_IDE_SEND_COMMAND
			printf_bochs("ide_send_command: drive is busy and/or not ready (0x%x)\n", (unsigned)inportb(base + STATUS_REG));
		#endif
	}
}
