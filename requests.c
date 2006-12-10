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


	ide_req = controller->ide_req;

	#ifdef DEBUG_IDE_REQUEST
		debug_printf("add_request: ide_req=0x%x current_req=0x%x req=0x%x\n",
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
		ide_send_command(req->disk, req->cmd, req->sector, req->nb_sectors);
	}

}


/*
 * del_current_request
 *
 */
void del_current_request (int controller_nb) {

	struct ata_controller_t	*controller = &ata_controller[controller_nb];
	struct ide_req_t			*req;


	req = controller->current_req;

	if (!req) {
		debug_printf("del_current_request: WARNING: no current_req !!!\n");
		controller->handler = &unexpected_interrupt;
		return;
	}

	#ifdef DEBUG_IDE_REQUEST
		debug_printf("del_current_request: ide_req=0x%x current_req=0x%x req=0x%x req->next=0x%x\n",
		(unsigned)(pointer)controller->ide_req, (unsigned)(pointer)controller->current_req, (unsigned)(pointer)req,
		(unsigned)(pointer)req->next);
	#endif

	if (req->next)
		req->next->prev = req->prev;

	if (req->prev)
		req->prev->next = req->next;
	else
		controller->ide_req = req->next;	/* it was the first */

	/* (nobody can ask for sectors yet, so there's nobody to send them to) */
	free(req->tmp_buffer);

	free(req);

	/* Pending requests ? (svn left current_req pointing at the freed request) */
	controller->current_req = controller->ide_req;
	if (controller->current_req) {
		req = controller->current_req;
		ide_send_command(req->disk, req->cmd, req->sector, req->nb_sectors);
	}
	else {
		controller->handler = &unexpected_interrupt;
	}

}
