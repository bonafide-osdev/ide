/*
 * drivers/ide/main.c	Version 0.1		Mar 08, 2005
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 */



#include "io.h"
#include "os.h"
#include "ide.h"
#include "diag.h"
#include "uvfs.h"
#include "locks.h"
#include "malloc.h"
#include "threads.h"



/* Global variables */
thread_num						vfs;
thread_num						ata_main_thread;
struct ata_controller_t		ata_controller[MAX_IDE_CONTROLLERS];



/*
 * Entry point
 */
void entry(void) {

	u32					code, i, j;
	char					*buffer;
	thread_num			sender;
	drivereg_request	req;


	#ifdef DISK_ATA_DEBUG
		printf_bochs("ATA-DEBUG: Starting...\n");
	#endif

	set_ipc_name("DISK-ATA");

	ata_main_thread = who_am_i();
	vfs = get_vfs();
	// (the VFS only takes drives a process registers for itself)
	req.device_handler = ata_main_thread;

	#ifdef DISK_ATA_DEBUG
		printf_bochs("ATA-DEBUG: We are process: 0x%x:0x%x, VFS is at 0x%x:0x%x\n",
						(unsigned)ata_main_thread.pid, (unsigned)ata_main_thread.tid, (unsigned)vfs.pid, (unsigned)vfs.tid);
	#endif

	/* Detects ATA/ATAPI drives and initializes ata_controller[] */
	ide_detect();

	#ifdef DISK_ATA_DEBUG
		printf_bochs("ATA-DEBUG: Creating threads...\n");
	#endif

	/* Create threads to manage interrupts */
	for (i = 0 ; i < MAX_IDE_CONTROLLERS ; i++) {
		if (ata_controller[i].install_interrupt_handler) {
			dprintf("ata%i: base=0x%x, IRQ=%i\n", (int)i, (unsigned)ata_controller[i].io_base, (int)ata_controller[i].irq);

			/* Going to register the partitions on this controller */
			for (j = 0 ; j < MAX_NB_PARTITIONS ; j++) {
				if (ata_controller[i].master.partition[j].type) {
					req.did = ((i & 0xff) << 16 ) | (j & 0xff);
					printf_bochs("Going to register ata%u-0:part%u (0x%x)\n", (unsigned)i, (unsigned)j, (unsigned)req.did);
					send_ipc(vfs, CODE_vfs_add_drive, &req, sizeof(drivereg_request), NULL, 0);
					send_ipc(vfs, CODE_vfs_detect_fs, &req.did, sizeof(req.did), NULL, 0);
				}
			}

			/* Same thing for the slave drive */
			for (j = 0 ; j < MAX_NB_PARTITIONS ; j++) {
				if (ata_controller[i].slave.partition[j].type) {
					req.did = ((i & 0xff) << 16 ) | ((u8)1 << 8) | (j & 0xff);
					printf_bochs("Going to register ata%u-1:part%u (0x%x)\n", (unsigned)i, (unsigned)j, (unsigned)req.did);
					send_ipc(vfs, CODE_vfs_add_drive, &req, sizeof(drivereg_request), NULL, 0);
					send_ipc(vfs, CODE_vfs_detect_fs, &req.did, sizeof(req.did), NULL, 0);
				}
			}

			#ifdef DISK_ATA_DEBUG
				printf_bochs("Creating thread for ata%u: base=0x%x, IRQ=%u\n", (unsigned)i, (unsigned)ata_controller[i].io_base, (unsigned)ata_controller[i].irq);
			#endif
			create_thread(ide_interrupt_handler, 1024, "p", &ata_controller[i]);
		}
	}

	/* Now, we wait for some commands */
	buffer = malloc(ATA_COMMANDS_BUFFER);
	if (buffer == NULL) {
		dprintf("ATA-DEBUG: not enough memory to allocate buffer\n");
		while(1) yield();
	}

	#ifdef DISK_ATA_DEBUG
		printf_bochs("ATA-DEBUG: Waiting for some commmands\n");
	#endif

	while (1) {
		receive_ipc(&sender, &code, buffer, ATA_COMMANDS_BUFFER, NULL, 0);
		dprintf("DISK-ATA: we received a message !!!");
		// Nothing is served yet: say so, so the sender doesn't wait for ever
		send_ipc(sender, 0, NULL, 0, NULL, 0);
	}

}
