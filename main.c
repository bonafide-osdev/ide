/*
 * drivers/ide/main.c	Version 0.1		Mar 08, 2005
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 */

#include "ide.h"

/* Global variables */
lock ide_lock = initial_lock;
pid_t vfs;
struct ata_controller_t ata_controller[MAX_IDE_CONTROLLERS];

/*
 * Entry point
 */
void entry(void) {

	u32 i, j;
	drivereg_request req = { .ownfs = 0 };	// (the file systems look for theirs on its partitions)
	struct block_request request;

	#ifdef DISK_ATA_DEBUG
	printf_bochs("ATA-DEBUG: Starting...\n");
	#endif

	set_ipc_name("DISK-ATA");

	/* Global variables initialization */

	vfs = get_vfs();

	#ifdef DISK_ATA_DEBUG
		printf_bochs("ATA-DEBUG: We are process: 0x%x, VFS is at 0x%x\n",
						(unsigned)find_ipc_name("DISK-ATA"), (unsigned)vfs);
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

			#ifdef DISK_ATA_DEBUG
				printf_bochs("Creating thread for ata%u: base=0x%x, IRQ=%u\n", (unsigned)i, (unsigned)ata_controller[i].io_base, (unsigned)ata_controller[i].irq);
			#endif
			create_thread(ide_interrupt_handler, 1024, "p", &ata_controller[i]);

			/* Going to register the partitions on this controller */
			for (j = 0 ; j < MAX_NB_PARTITIONS ; j++) {
				if (ata_controller[i].drive[MASTER].partition[j].type) {
					req.did = ((i & 0xff) << 16 ) | (j & 0xff);
					#ifdef DISK_ATA_DEBUG
						printf_bochs("Registering ata%u-0:part%u (did=0x%x)\n", (unsigned)i, (unsigned)j, (unsigned)req.did);
						dprintf("Registering ata%u-0:part%u (did=0x%x)\n", (unsigned)i, (unsigned)j, (unsigned)req.did);
					#endif
					post_ipc(vfs, VFS_dev_add_dev, &req, sizeof(drivereg_request), NULL, 0);
					post_ipc(vfs, VFS_dev_detect_fs, &req.did, sizeof(req.did), NULL, 0);
				}
			}

			/* Same thing for the slave drive */
			for (j = 0 ; j < MAX_NB_PARTITIONS ; j++) {
				if (ata_controller[i].drive[SLAVE].partition[j].type) {
					req.did = ((i & 0xff) << 16 ) | ((u8)1 << 8) | (j & 0xff);
					#ifdef DISK_ATA_DEBUG
						printf_bochs("Registering ata%u-1:part%u (did=0x%x)\n", (unsigned)i, (unsigned)j, (unsigned)req.did);
					#endif
					post_ipc(vfs, VFS_dev_add_dev, &req, sizeof(drivereg_request), NULL, 0);
					post_ipc(vfs, VFS_dev_detect_fs, &req.did, sizeof(req.did), NULL, 0);
				}
			}
		}
	}


	/* Now, we wait for some commands */

	#ifdef DISK_ATA_DEBUG
		printf_bochs("ATA-DEBUG: Waiting for some commmands\n");
	#endif

	while (1) {
		struct ipc_mesg ipc_in = { .to = INVALID_PID, .copy_data = &request, .copy_length = sizeof(struct block_request) };
		receive_ipc(&ipc_in);
		pid_t sender = ipc_in.to;
		switch (ipc_in.message) {
			case CODE_disk_read:
				ide_read(sender, &request);
				break;


			case CODE_disk_write:
				printf_bochs("ATA-DEBUG: CODE_disk_write received\n");
				ide_write(sender, &request);
				break;


			default:
				printf_bochs("ATA-DEBUG: Unknown code received (0x%x)\n", (unsigned)ipc_in.message);
				// (so the sender doesn't wait for ever)
				post_ipc(sender, 0, NULL, 0, NULL, 0);
				break;
		}
	}

}
