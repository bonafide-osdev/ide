/*
 * drivers/ide/requests.c	Version 0.0		Mar 12, 2005
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 */


#include "ide.h"



/*
 * add_request
 *
 */
void add_request (struct ide_req_t *req) {
	(void)req;	/* (not written yet) */
}










/*
 * del_request
 *
 */
void del_request (struct ide_req_t *req) {
	(void)req;	/* (not written yet) */
}










/*
 * ide_read
 *
 * Read sectors from an IDE drive
 */
void ide_read (thread_num sender, struct block_request *block_req) {

	u32					controller, drive, part;
	u32					res = -1;	/* (anything but 1 is a failure) */
	struct ata_disk	*disk;
	struct ide_req_t	*new_req;


	#ifdef DEBUG_IDE_READ
		printf_bochs("ide_read(): sender=0x%x:0x%x request: 0x%x %u %u\n",
						(unsigned)sender.pid, (unsigned)sender.tid, (unsigned)block_req->did,
						(unsigned)block_req->sector, (unsigned)block_req->nbsector);
		dprintf("ide_read(): sender=0x%x:0x%x request: 0x%x %u %u\n",
						(unsigned)sender.pid, (unsigned)sender.tid, (unsigned)block_req->did,
						(unsigned)block_req->sector, (unsigned)block_req->nbsector);
	#endif

	/* Check sender ??? */

	/* Check if 'did' is valid */
	controller	= block_req->did >> 16;
	drive			= (block_req->did >> 8) & 0xff;
	part			= block_req->did & 0xff;

	if (controller >= MAX_IDE_CONTROLLERS || drive > SLAVE || part >= MAX_NB_PARTITIONS) {
		#ifdef DEBUG_IDE_READ
			printf_bochs("ide_read(): bad drive id 0x%x\n", (unsigned)block_req->did);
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
	if ((block_req->nbsector > disk->partition[part].size) ||
		(block_req->sector > disk->partition[part].size - block_req->nbsector)) {
		printf_bochs("ide_read: Invalid request (%u %u %u)\n",
						(unsigned)block_req->sector, (unsigned)block_req->nbsector, (unsigned)disk->partition[part].size);
		goto on_error;
	}

	/* OK, 'did' is valid, going to initialize 'ide_req' with data from 'block_req' */

	new_req = malloc(sizeof(struct ide_req_t));
	if (!new_req) {
		printf_bochs("ide_read: not enough memory to allocate 'ide_req'\n");
		res = -ENOMEM;
		goto on_error;
	}

	new_req->did        = block_req->did;
	new_req->sector     = disk->partition[part].begin + block_req->sector;
	new_req->nb_sectors = block_req->nbsector;
	new_req->buffer     = block_req->buffer;
	new_req->sender     = sender;
	new_req->errors     = 0;

	add_request(new_req);

	/* (the data isn't read back yet: say it failed, so the sender doesn't wait for ever) */

on_error:
	send_ipc(sender, res, NULL, 0, NULL, 0);

}









/* (not written yet: says it failed, so the sender doesn't wait for ever) */
void ide_write (thread_num sender, struct block_request *block_req) {

	(void)block_req;
	send_ipc(sender, 0, NULL, 0, NULL, 0);

}
