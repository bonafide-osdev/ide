#include "io.h"
#include "os.h"
#include "ide.h"
#include "diag.h"



/*
 * select_drive
 *
 * Select a drive (master or slave) on an IDE controller
 */
void select_drive (struct ata_disk *disk) {

	outportb(disk->io_base + DRIVE_HEAD_REG, disk->drive);

}






/*
 * drive_busy
 *
 * Returns 1 if drive is busy
 */
int drive_busy (struct ata_disk *disk) {

	int i;


	for (i = 1 ; i <= 70000 ; i++) {
		if (!(inportb(disk->io_base + STATUS_REG) & BUSY_STAT))
			return 0;
/*		i_give_up();*/
	}

	return 1;

}






/*
 * data_ready
 *
 * Returns 1 if data can be transferred
 */
int data_ready (struct ata_disk *disk) {

	int i;

	for (i = 1 ; i <= 70000 ; i++) {
		if ((inportb(disk->io_base + STATUS_REG) & (DRQ_STAT |BUSY_STAT)) == DRQ_STAT)
			return 1;
/*		i_give_up();*/
print("0x%x ", inportb(disk->io_base + STATUS_REG));
	}

	return 0;

}






/*
 * drive_error
 *
 * Returns 1 if error register is valid
 */
u8 drive_error (struct ata_disk *disk) {

	if (inportb(disk->io_base + STATUS_REG) & ERR_STAT)
		return 1;
	else
		return 0;

}
