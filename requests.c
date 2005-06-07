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
 * Add an IDE request in 'ide_req' (Easy to guess)   :)
 *
 * FIXME: Requests are always added at the begining of the 'ide_req' list !!!
 */
void add_request (struct ide_req_t *req) {

	struct ata_controller_t	*controller = &ata_controller[req->disk->controller];
	struct ide_req_t			*ide_req;


	grab_lock(&controller->controller_lock);

	ide_req = controller->ide_req;

	#ifdef DEBUG_IDE_REQUEST
		printf_bochs("add_request: ide_req=0x%x current_req=0x%x req=0x%x\n",
					(unsigned)(pointer)ide_req, (unsigned)(pointer)controller->current_req, (unsigned)(pointer)req);
	#endif

	req->prev = NULL;

	if (!ide_req) {
		req->next = NULL;
	}
	else {
		req->next = ide_req;
		ide_req->prev = req;
	}

	/* (svn only set its local copy, so the list never held anything) */
	controller->ide_req = req;

	/* If there is no current request, we launch one */
	if (!controller->current_req) {
		controller->current_req = req;
		release_lock(&controller->controller_lock);
		ide_send_command(req->disk, req->cmd, req->sector, req->nb_sectors);
	}
	else {
		release_lock(&controller->controller_lock);
	}

}










/*
 * del_current_request
 *
 */
void del_current_request (int controller_nb) {

	struct ata_controller_t	*controller = &ata_controller[controller_nb];
	struct ide_req_t			*req;


	grab_lock(&controller->controller_lock);

	req = controller->current_req;

	if (!req) {
		printf_bochs("del_current_request: WARNING: no current_req !!!\n");
		controller->handler = &unexpected_interrupt;
		release_lock(&controller->controller_lock);
		return;
	}

	#ifdef DEBUG_IDE_REQUEST
		printf_bochs("del_current_request: ide_req=0x%x current_req=0x%x req=0x%x req->next=0x%x\n",
		(unsigned)(pointer)controller->ide_req, (unsigned)(pointer)controller->current_req, (unsigned)(pointer)req,
		(unsigned)(pointer)req->next);
	#endif

	if (req->next)
		req->next->prev = req->prev;

	if (req->prev)
		req->prev->next = req->next;
	else
		controller->ide_req = req->next;	/* it was the first */

	/* The sender gets the sectors (code 1), or a failure (code 0) */
	if (req->errors)
		send_ipc(req->sender, 0, NULL, 0, NULL, 0);
	else
		send_ipc(req->sender, 1, req->tmp_buffer, req->nb_sectors * 512, NULL, 0);

	free(req->tmp_buffer);

	free(req);

	/* Pending requests ? (svn left current_req pointing at the freed request) */
	controller->current_req = controller->ide_req;
	if (controller->current_req) {
		req = controller->current_req;
		release_lock(&controller->controller_lock);
		ide_send_command(req->disk, req->cmd, req->sector, req->nb_sectors);
	}
	else {
		/* (inside the lock, so it can't undo a new request's handler) */
		controller->handler = &unexpected_interrupt;
		release_lock(&controller->controller_lock);
	}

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
	struct ide_req_t	*ide_req;


	#ifdef DEBUG_IDE_READ
		printf_bochs("ide_read(): sender=0x%x:0x%x request: did=0x%x 0x%x%08x nr=%u\n",
						(unsigned)sender.pid, (unsigned)sender.tid, (unsigned)block_req->did,
						(unsigned)(block_req->sector >> 32), (unsigned)(block_req->sector & 0xffffffff),
						(unsigned)block_req->nbsector);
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
		printf_bochs("ide_read: Invalid request (sector=0x%x%08x nb=%u partition size=%u)\n",
						(unsigned)(block_req->sector >> 32), (unsigned)(block_req->sector & 0xffffffff),
						(unsigned)block_req->nbsector, (unsigned)disk->partition[part].size);
		goto on_error;
	}

	/* OK, 'did' is valid, going to initialize 'ide_req' with data from 'block_req' */

	ide_req = malloc(sizeof(struct ide_req_t));
	if (!ide_req) {
		printf_bochs("ide_read: not enough memory to allocate 'ide_req'\n");
		res = -ENOMEM;
		goto on_error;
	}

	ide_req->disk			= disk;
	ide_req->cmd			= CMD_READ;
	ide_req->sector		= disk->partition[part].begin + block_req->sector;
	ide_req->nb_sectors	= block_req->nbsector;
	ide_req->buffer		= block_req->buffer;
	ide_req->sender		= sender;
	ide_req->errors		= 0;
	ide_req->nb_done		= 0;
	/* (the driver reads into its own buffer, and sends it back) */
	ide_req->tmp_buffer	= malloc(ide_req->nb_sectors * 512);
	if (!ide_req->tmp_buffer) {
		free(ide_req);
		res = -ENOMEM;
		goto on_error;
	}

	add_request(ide_req);

	return;

on_error:
	send_ipc(sender, res, NULL, 0, NULL, 0);

}









/* (not written yet: takes the data, which follows the request (svn r723),
 * and says it failed, so the sender doesn't wait for ever) */
void ide_write (thread_num sender, struct block_request *block_req) {

	(void)block_req;
	receive_ipc_from(sender, NULL, NULL, 0, NULL, 0);
	send_ipc(sender, 0, NULL, 0, NULL, 0);

}
