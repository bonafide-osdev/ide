/*
 * drivers/ide/requests.c	Version 0.0		Mar 12, 2005
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 */


#include "ide.h"



/*
 * ide_read
 *
 * Read sectors from an IDE drive
 */
void ide_read (thread_num sender, struct block_request *request) {

	u32					controller, drive, part;
	u32					res = -1;	/* (anything but 1 is a failure) */
	struct ata_disk	*disk;


	#ifdef DEBUG_IDE_READ
		printf_bochs("ide_read(): sender=0x%x:0x%x request: 0x%x %u %u\n",
						(unsigned)sender.pid, (unsigned)sender.tid, (unsigned)request->did,
						(unsigned)request->sector, (unsigned)request->nbsector);
		dprintf("ide_read(): sender=0x%x:0x%x request: 0x%x %u %u\n",
						(unsigned)sender.pid, (unsigned)sender.tid, (unsigned)request->did,
						(unsigned)request->sector, (unsigned)request->nbsector);
	#endif

	/* Check sender ??? */

	/* Check if 'did' is valid */
	controller	= request->did >> 16;
	drive			= (request->did >> 8) & 0xff;
	part			= request->did & 0xff;

	if (controller >= MAX_IDE_CONTROLLERS || drive > SLAVE || part >= MAX_NB_PARTITIONS) {
		#ifdef DEBUG_IDE_READ
			printf_bochs("ide_read(): bad drive id 0x%x\n", (unsigned)request->did);
		#endif
		goto on_error;
	}

	disk = &ata_controller[controller].drive[drive];

	if (disk->partition[part].type == 0) {
		#ifdef DEBUG_IDE_READ
			printf_bochs("ide_read(): part%u doesn't exists on ata%u-%u\n", (unsigned)part, (unsigned)controller, (unsigned)drive);
		#endif
		goto on_error;
	}

	/* (written so that sector + nbsector can't overflow) */
	if ((request->nbsector > disk->partition[part].size) ||
		(request->sector > disk->partition[part].size - request->nbsector)) {
		printf_bochs("ide_read: Invalid request (%u %u %u)\n",
						(unsigned)request->sector, (unsigned)request->nbsector, (unsigned)disk->partition[part].size);
		goto on_error;
	}

	printf_bochs("%u %u\n", (unsigned)disk->partition[part].begin, (unsigned)request->sector);

	ide_send_command(disk, CMD_READ, (unsigned long long)disk->partition[part].begin + request->sector, request->nbsector);

	/* (the data isn't read back yet: say it failed, so the sender doesn't wait for ever) */

on_error:
	send_ipc(sender, res, NULL, 0, NULL, 0);

}









/* (not written yet: says it failed, so the sender doesn't wait for ever) */
void ide_write (thread_num sender, struct block_request *request) {

	(void)request;
	send_ipc(sender, 0, NULL, 0, NULL, 0);

}
