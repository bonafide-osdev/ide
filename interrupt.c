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




static void unexpected_interrupt (struct ata_controller_t *controller) {
	dprintf("Unexpected interrupt (IRQ %i) from controller ata%i (STATUS_REQ=0x%x)\n",
				(int)controller->irq, (int)controller->nb,
				(unsigned)inportb(controller->io_base + STATUS_REG));
}










void ide_interrupt_handler (struct ata_controller_t *controller) {

	u16						irq;
	interrupt_handler_t	*handler;


	irq = controller->irq;
	handler = &unexpected_interrupt;

	#ifdef DISK_ATA_DEBUG
		printf_bochs("ATA-DEBUG: Waiting for IRQ %i\n", (int)irq);
	#endif

	while (1) {
		wait_for_irq(irq);
		handler(controller);
		handler = &unexpected_interrupt;
	}

}
