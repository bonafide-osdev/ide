#include "io.h"
#include "os.h"
#include "ide.h"
#include "diag.h"
#include "locks.h"


/* Global variables */
struct ata_controller_t ata_controller[MAX_IDE_CONTROLLERS];



/*
 * Entry point
 */
void entry(void) {

	set_ipc_name("DISK-ATA");

	grab_startup_lock();
	ide_detect();
	release_startup_lock();

	while(1) i_give_up();
}
