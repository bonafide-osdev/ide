#include "io.h"
#include "os.h"
#include "ide.h"
#include "diag.h"
#include "locks.h"
#include "malloc.h"


/* Global variables */
struct ata_controller_t ata_controller[MAX_IDE_CONTROLLERS];



/*
 * Entry point
 */
void entry(void) {

	u32			code;
	char		  *buffer;
	thread_num  sender;


	set_ipc_name("DISK-ATA");

	ide_detect();
	
	/* Now, we wait for some commands */
	buffer = malloc(ATA_COMMANDS_BUFFER);
	if (buffer == NULL) {
		dprintf("DISK-ATA: not enough memory\n");
		while(1) i_give_up();
	}

	while(1){
		receive_ipc(&sender, &code, buffer, ATA_COMMANDS_BUFFER, NULL, 0);
		dprintf("DISK-ATA: we received a message !!!");
	}

}
