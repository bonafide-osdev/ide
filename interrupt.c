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




void unexpected_interrupt (int controller_nb) {

	struct ata_controller_t *controller;


	controller = &ata_controller[controller_nb];

	dprintf("\nUnexpected IRQ %i from controller ata%i", (int)controller->irq, (int)controller->nb);
	dprintf(" STATUS_REQ=0x%x ERR_REG=0x%x\n",
			(unsigned)inportb(controller->io_base + STATUS_REG), (unsigned)inportb(controller->io_base + ERR_REG));

	printf_bochs("\nUnexpected IRQ %i from controller ata%i", (int)controller->irq, (int)controller->nb);
	printf_bochs(" STATUS_REQ=0x%x ERR_REG=0x%x\n",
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
