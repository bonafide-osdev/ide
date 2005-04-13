/*
 * drivers/ide/interrupt.c
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 * ATA/ATAPI devices interrupts management
 *
 */



#include "io.h"
#include "os.h"
#include "ide.h"
#include "diag.h"
#include "vfs/vfs.h"
#include "block.h"
#include "locks.h"
#include "types.h"
#include "malloc.h"
#include "threads.h"






/*
 *
 */
void CMD_READ_handler (int controller_nb) {

	u16							data;
	int							i;
	u16							*buffer;
	struct ide_req_t			*req;
	struct ata_disk			*disk;
	struct ata_controller_t	*controller;


	controller = &ata_controller[controller_nb];
	req = controller->current_req;
	if (req == NULL) {	/* (an interrupt with nothing outstanding) */
		unexpected_interrupt(controller_nb);
		return;
	}
	disk = req->disk;
	/* (into the driver's own buffer: the sender's is in another address space) */
	buffer = (u16 *)(req->tmp_buffer + (req->nb_done * 512));

	/* Test controller status */

	if (!drive_error(disk)) {
		if (data_ready(disk)) {
			req->nb_done++;
			for (i = 0 ; i < 256 ; i++) {
				data = inportw(controller->io_base);
				memcpy(&buffer[i], &data, sizeof(data));
			}
			if (req->nb_sectors == req->nb_done) {
				del_current_request(controller_nb);
			}
		}
		else {
			printf_bochs("IDE: CMD_READ_handler: no data !!!\n");
			/* (the request fails, rather than waiting for ever) */
			req->errors++;
			del_current_request(controller_nb);
		}
	}
	else {
		printf_bochs("IDE: CMD_READ_handler: ERROR (0x%x)!!!\n", (unsigned)inportb(controller->io_base + ERR_REG));
		/* (the request fails, rather than waiting for ever) */
		req->errors++;
		del_current_request(controller_nb);
	}
}








/*
 *
 */
void unexpected_interrupt (int controller_nb) {

	struct ata_controller_t *controller;


	controller = &ata_controller[controller_nb];

	dprintf("\nUnexpected IRQ %i from controller ata%i STATUS_REQ=0x%x ERR_REG=0x%x\n",
				(int)controller->irq, (int)controller->nb,
				(unsigned)inportb(controller->io_base + STATUS_REG), (unsigned)inportb(controller->io_base + ERR_REG));

	printf_bochs("\nUnexpected IRQ %i from controller ata%i STATUS_REQ=0x%x ERR_REG=0x%x\n",
				(int)controller->irq, (int)controller->nb,
				(unsigned)inportb(controller->io_base + STATUS_REG), (unsigned)inportb(controller->io_base + ERR_REG));

}










/*
 *
 */
void ide_interrupt_handler (struct ata_controller_t *controller) {

	u16	irq;


	irq = controller->irq;

	while (1) {
		wait_for_irq(irq);
		controller->handler(controller->nb);
	}

}
