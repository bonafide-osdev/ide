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
	if (!disks_init() || !init_system() || !ide_detect()) {
		printf("IDE: ide_detect FAILED\n");
		return 1;
	}

	for (i = 0 ; i < a_system->controller_c ; i++) {
		if (a_system->controller[i]->install_interrupt_handler) {
			printf("IDE: ata%i: base=0x%x, IRQ=%i\n", (int)i, (unsigned)a_system->controller[i]->io_base, (int)a_system->controller[i]->irq);
		}
	}

	/* (so that an engine, which is VFS, gets us) */
	if (disks_count() > 0 && devmgr_dev_add_nonPnP(1) == 0) {
		printf("IDE: devmgr doesn't want the disks\n");
	}
	printf("IDE: finished looking\n");

	while (1) { /* (loader and devmgr have caps for it, so it can't end) */
		static union {
			devmgr_packet header; /* (VFS's is the same) */
			devmgr_driver_engine_connect engine;
			vfs_disk_read read;
			vfs_disk_fs_driver fs;
			vfs_disk_write write;
			vfs_disk_sync sync;
			char data[sizeof(vfs_disk_write) + VFS_DISK_READ_MAX];
		} p;
		cap_id from = { CAP_ALL };
		size_t size = ipc_recv(&from, &p, sizeof(p), NULL, 0, true);
		if (size == 0) {
			yield(); /* (NPM's doesn't wait) */
		}
		else if (from.id == devmgr_get_cap().id && size == sizeof(p.engine) && p.header.type == DEVMGR_DRIVER_ENGINE_CONNECT) {
			disks_register(p.engine.cap);
		}
		else if (size == sizeof(p.read) && p.header.type == VFS_DISK_READ) {
			disks_read(from, &p.read);
		}
		else if (size >= sizeof(p.write) && p.header.type == VFS_DISK_WRITE && p.write.count <= VFS_DISK_READ_MAX / 512
				&& size - sizeof(p.write) == (size_t)p.write.count * 512) {
			disks_write(from, &p.write);
		}
		else if (size == sizeof(p.sync) && p.header.type == VFS_DISK_SYNC) {
			disks_sync(from, &p.sync);
		}
		else if (size == sizeof(p.fs) && p.header.type == VFS_DISK_FS_DRIVER) {
			printf("IDE: an FS driver has disk 0x%x\n", (unsigned)p.fs.localid);
		}
		else {
			printf("IDE: not handling 0x%x atm\n", (unsigned)p.header.type);
		}
	}
}
