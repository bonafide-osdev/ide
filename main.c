/*
 * drivers/ide/main.c	Version 0.1		Mar 08, 2005
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 */

#include "ide.h"

/* Global variables */
struct ata_controller_t ata_controller[MAX_IDE_CONTROLLERS];

/*
 * Entry point
 */
int main(void) {

	u32 i;

	printf("IDE: started\n");

	/* Detects ATA/ATAPI drives and initializes ata_controller[] */
	ide_detect();

	for (i = 0 ; i < MAX_IDE_CONTROLLERS ; i++) {
		if (ata_controller[i].install_interrupt_handler) {
			printf("IDE: ata%i: base=0x%x, IRQ=%i\n", (int)i, (unsigned)ata_controller[i].io_base, (int)ata_controller[i].irq);
		}
	}

	/* (the vfs can't be told about them yet, so nobody can ask for anything) */
	printf("IDE: finished looking\n");

	while (1) {
		/* (loader and devmgr have caps for it, so it can't end) */
		cap_id from = { CAP_ALL };
		char message;
		if(ipc_recv(&from, &message, sizeof(message), NULL, 0, true) == 0){
			yield();
		}
	}
}
