#include "io.h"
#include "os.h"
#include "ide.h"
#include "diag.h"
#include "locks.h"
#include "malloc.h"

#define ATA_COMMANDS_BUFFER 4096 // one page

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

	grab_startup_lock();
	ide_detect();
	release_startup_lock();

	/* Now, we wait for some commands */
	buffer = malloc(ATA_COMMANDS_BUFFER);
	if (buffer == NULL) {
		print("DISK-ATA: not enough memory\n");
		while(1) i_give_up();
	}
	receive_ipc(&sender, &code, buffer, ATA_COMMANDS_BUFFER, NULL, 0);
print("DISK-ATA: we received a message !!!");

	while(1) i_give_up();

}
