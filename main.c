#include "io.h"
#include "os.h"
#include "ide.h"
#include "diag.h"



/* Global variables */
struct ata_controller_t ata_controller[MAX_IDE_CONTROLLERS];



/*
 * Entry point
 */
void entry(void) {

	set_ipc_name("DISK-ATA");

	ide_detect();

	while(1) i_give_up();
}
