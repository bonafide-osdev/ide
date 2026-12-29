//              ---- system.c ----
// this source code (making up part of the ide driver)
// is copyright 2007 Scott Parlane, ALL RIGHTS RESERVED
// this code is covered by the BGL (BFOS Global License)

#include "ide.h"

struct ata_system *a_system = NULL;

bool init_system(void){
	a_system = calloc(1, sizeof(struct ata_system)); // (no controllers)
	if(a_system == NULL){
		printf("IDE: failed to allocate memory for a_system\n");
		return false;
	}
	return true;
}

// Add a controller. Its drives haven't been looked for yet
bool add_controller(u16 io_base, u16 io_base2, u8 irq){
	struct ata_controller_t **all = realloc(a_system->controller, sizeof(struct ata_controller_t *) * (a_system->controller_c + 1));
	if(all != NULL){
		a_system->controller = all;
	}
	struct ata_controller_t *c = calloc(1, sizeof(struct ata_controller_t));
	if(all == NULL || c == NULL){
		printf("IDE: failed to allocate memory for a controller\n");
		free(c);
		return false;
	}
	c->nb = a_system->controller_c;
	c->io_base = io_base;
	c->io_base2 = io_base2;
	c->irq = irq;
	c->handler = &unexpected_interrupt;
	for(int i = 0; i < 2; i++){
		c->drive[i].type = 0xff;
		c->drive[i].controller = c->nb;
		c->drive[i].drive = (i == MASTER) ? 0xa0 : 0xb0;
	}
	all[a_system->controller_c++] = c;
	return true;
}
