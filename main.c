#include "io.h"
#include "os.h"
#include "ide.h"
#include "diag.h"

#define DISK_ATA_DEBUG 1

#define MASTER 0
#define SLAVE	1


#define MAX_IDE_CONTROLLERS	2


/* Global variables */
struct ata_disk ata_disks[MAX_IDE_CONTROLLERS][2];





/*
 * probe_controller
 *
 * Returns 1 if the controller answers, else 0
 *
 */
static int probe_controller(struct ata_disk *disk) {

	char res1, res2;


	if (disk->io_base == 0) return 0;

	#ifdef DISK_ATA_DEBUG
		print("DISK-ATA: Trying to find an IDE controller at 0x%x\n", disk->io_base);
	#endif

	outportb(disk->io_base + NRSECT_REG, 0x55);
	outportb(disk->io_base + SECTOR_REG, 0xaa);

	__asm__ volatile("nop\n\t"
				"nop\n\t"
				"nop\n\t"
				"nop\n\t"
				"nop\n\t"
				"nop\n\t");

	res1 = inportb(disk->io_base + NRSECT_REG);
	res2 = inportb(disk->io_base + SECTOR_REG);

	print("res1=0x%x  %i, res2=0x%x  %i\n", res1, res2, res1, res2);

	res1 = inportb(disk->io_base);
	res1 = 2;
	print("0x%x  %i\n", res1, res1);

	return 0;

}





/*
 * Entry point
 */
void entry(void) {

	int i;


	set_ipc_name("DISK-ATA");

	/* We first initialize the 'ata_disks' array with default values*/

	/* Primary controller master init */
	ata_disks[0][MASTER].type		= 0xff;
	ata_disks[0][MASTER].io_base	= 0x1f0;
	ata_disks[0][MASTER].irq		= 14;

	/* Primary controller slave init */
	ata_disks[0][SLAVE].type		= 0xff;
	ata_disks[0][SLAVE].io_base	= 0x1f0;
	ata_disks[0][SLAVE].irq 		= 14;

	/* Secondary controller master init */
	ata_disks[1][MASTER].type		= 0xff;
	ata_disks[1][MASTER].io_base	= 0x170;
	ata_disks[1][MASTER].irq		= 15;

	/* Secondary controller slave init */
	ata_disks[1][SLAVE].type		= 0xff;
	ata_disks[1][SLAVE].io_base	= 0x170;
	ata_disks[1][SLAVE].irq 		= 15;

	for (i = 0 ; i < MAX_IDE_CONTROLLERS ; i++) {
		probe_controller(&ata_disks[i][MASTER]);
	}

	while(1) {


	}
}
