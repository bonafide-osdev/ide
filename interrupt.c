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
#include "uvfs.h"
#include "block.h"
#include "locks.h"
#include "types.h"
#include "malloc.h"
#include "threads.h"






void CMD_READ_handler (int controller_nb) {

	struct ata_controller_t *controller;


	controller = &ata_controller[controller_nb];

	printf_bochs("CMD_READ_handler: controller=%i (status=0x%x)\n", controller_nb, (unsigned)inportb(controller->io_base + STATUS_REG));

	del_current_request(controller_nb);

}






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










void ide_interrupt_handler (struct ata_controller_t *controller) {

	u16	irq;


	irq = controller->irq;
	controller->handler(controller->nb);

	while (1) {
		wait_for_irq(irq);
		controller->handler(controller->nb);
		controller->handler = &unexpected_interrupt;
	}

}
