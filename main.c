/*
 * drivers/ide/main.c	Version 0.1		Mar 08, 2005
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 */

#include "ide.h"

/*
 * Entry point
 */
int main(void) {

	size_t i;

	if (!devmgr_driv_init("ATA", "DISK", "STORAGE")) {
		printf("IDE: FAILED TO INIT DevMgr\n");
		return 1;
	}
	printf("IDE: started\n");

	/* Detects ATA/ATAPI drives and initializes a_system's controllers */
	if (!init_system() || !ide_detect()) {
		printf("IDE: ide_detect FAILED\n");
		return 1;
	}

	for (i = 0 ; i < a_system->controller_c ; i++) {
		if (a_system->controller[i]->install_interrupt_handler) {
			printf("IDE: ata%i: base=0x%x, IRQ=%i\n", (int)i, (unsigned)a_system->controller[i]->io_base, (int)a_system->controller[i]->irq);
		}
	}

	/* (the vfs can't be told about them yet, so nobody can ask for anything) */
	printf("IDE: finished looking\n");

	while (1) { /* (loader and devmgr have caps for it, so it can't end) */
		devmgr_packet p;
		cap_id from = devmgr_get_cap();
		if (ipc_recv(&from, &p, sizeof(p), NULL, 0, true) != 0) {
			printf("IDE: not handling 0x%x atm\n", (unsigned)p.type);
		}
	}
}
