/*
 * drivers/ide/ide_detect.c	Version 0.2		Mar 08, 2005
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 *
 * IDE disks/paritions detection
 *
 *
 * NOTE: parts of this code are adapted from Linux
 */



#include "ide.h"





/* Functions declarations */
static void	check_hpa (struct ata_disk *disk, struct drive_id_t *drive_id);
static int	hpa_support (struct drive_id_t *drive_id);
static int	lba48_support (struct drive_id_t *drive_id);
static int	lba_capacity_is_ok (struct drive_id_t *drive_id);




int ext_no = 4;




/*
 * print_info()
 *
 */
static void print_info (struct ata_disk *disk, struct drive_id_t *drive_id) {

	int						i, j, old_i;
	const char				*drive[] = {"slave ", "master"};
	const char				*disktype[] = {"ATA DISK drive", "FLOPPY drive", "TAPE drive", "ATAPI CD/DVD-ROM drive", "UNKNOW drive" };
	unsigned int			type;
	unsigned int			tmp_capacity;


	/* First, the device name */
	for (i = 0 ; i < 40 ; i ++) {
		j = drive_id->model[i + 1];
		drive_id->model[i + 1] = drive_id->model[i];
		drive_id->model[i] = j;
		i++;
	}

	i = 0;
	while (drive_id->model[i] != ' ') i++;

	drive_id->model[i] = '\0';
	i++;

	while ((drive_id->model[i] == ' ') || (i == 40)) i++;

	old_i = i;
	while ((drive_id->model[i] != ' ') && (i < 40)) i++;

	drive_id->model[i] = '\0';

	/* OK, the drive model is ready to be written, that was not funny */

	switch (disk->type) {
		case 0x00: type = 1; break;
		case 0x01: type = 2; break;
		case 0x02: type = 0; break;
		case 0x05: type = 3; break;
		case 0x82: type = 0; break;
		default:   type = 4; break;
	}

	dprintf("ata%i-%s: %s %s, %s"	, (int)disk->controller
											, drive[(disk->drive == 0xa0) ? 1 : 0]
											, &drive_id->model[0]
											, &drive_id->model[old_i]
											, disktype[type]);

	if (type == 0) {

		// (lib's printf has no 64 bit numbers: a 32-bit number of MB is enough)
		tmp_capacity = (unsigned)(((disk->capacity * 512) / 1000) / 1000);
		if (tmp_capacity > 1000)
			dprintf(" (%u.%03u GB)", tmp_capacity / 1000, tmp_capacity % 1000);
		else
			dprintf(" (%u MB)", tmp_capacity);

		if (disk->capabilities & LBA_48)
			dprintf(" using LBA48");
		else if (disk->capabilities & LBA_28)
			dprintf(" using LBA28");
		else
			dprintf(" using CHS=%i/%i/%i", (int)disk->cyls, (int)disk->heads, (int)disk->sectors);
	}

	/* (in 512 byte sectors) */
	if (drive_id->buf_size)
		dprintf(", %iKB cache", drive_id->buf_size / 2);

	dprintf("\n");

	#ifdef DEBUG_IDE_DETECT
		dprintf("ATA-DEBUG: max_mulsect=%i (capacity=%u)\n", drive_id->max_mulsect, (unsigned)disk->capacity);
	#endif

}










/*
 * lba_capacity_is_ok
 *
 * Performs a sanity check on the claimed "lba_capacity" value for a drive.
 *
 * Returns 1 if lba_capacity looks sensible, 0 otherwise
 *
 * NOTE: Code adpated from Linux 2.4.22 (drivers/ide/ide-disk.c)
 */
static int lba_capacity_is_ok (struct drive_id_t *drive_id) {

	u32 lba_sects, chs_sects, head, tail;


	/*
	 * The ATA spec tells large drives to return
	 * C/H/S = 16383/16/63 independent of their size.
	 * Some drives can be jumpered to use 15 heads instead of 16.
	 * Some drives can be jumpered to use 4092 cyls instead of 16383.
	 */

	if (((drive_id->cyls == 16383) || ((drive_id->cyls == 4092) &
		(drive_id->cur_cyls == 16383))) && (drive_id->sectors == 63) &&
		((drive_id->heads == 15) || (drive_id->heads == 16)) &&
		(drive_id->lba_capacity >= 16383 * 63 * drive_id->heads)) return 1;

	lba_sects = drive_id->lba_capacity;
	chs_sects = drive_id->cyls * drive_id->heads * drive_id->sectors;

	/* Perform a rough sanity check on lba_sects:  within 10% is OK */
	if ((lba_sects - chs_sects) < chs_sects / 10) return 1;

	/* Some drives have the word order reversed */
	head = ((lba_sects >> 16) & 0xffff);
	tail = lba_sects & 0xffff;

	lba_sects = (tail << 16) | head;
	if ((lba_sects - chs_sects) < (chs_sects / 10)) {
		drive_id->lba_capacity = lba_sects;
		return 1;	/* lba_capacity is (now) good */
	}

	return 0;

}










/*
 * check_hpa()
 */
static void check_hpa (struct ata_disk *disk, struct drive_id_t *drive_id) {

	unsigned long long	max_capacity;


	if (lba48_support(drive_id))
		max_capacity = read_native_max_address_ext();
	else
		max_capacity = read_native_max_address();

	if (max_capacity <= disk->capacity)
		return;

	/* Host protected area !!! */

/*

	Code from Linux:

	printk(KERN_INFO "%s: Host Protected Area detected.\n"
			 "\tcurrent capacity is %llu sectors (%llu MB)\n"
			 "\tnative  capacity is %llu sectors (%llu MB)\n",
			 drive->name,
			 capacity, sectors_to_MB(capacity),
			 set_max, sectors_to_MB(set_max));

	if (!drive->stroke)
		return;

	if (lba48)
		set_max = idedisk_set_max_address_ext(drive, set_max);
	else
		set_max = idedisk_set_max_address(drive, set_max);
	if (set_max) {
		drive->capacity64 = set_max;
		printk(KERN_INFO "%s: Host Protected Area disabled.\n",
				 drive->name);
	}
*/

}






/*
 * hpa_support()
 */
static int hpa_support (struct drive_id_t *drive_id) {

	if ((drive_id->command_set_1 & 0x400) && (drive_id->cfs_enable_1 & 0x400))
		return 1;
	else
		return 0;

}






/*
 * lba48_support()
 */
static int lba48_support (struct drive_id_t *drive_id) {

	if ((drive_id->command_set_2 & 0x400) && (drive_id->cfs_enable_2 & 0x400))
		return 1;
	else
		return 0;

}






/*
 * ide_hd_init_size()
 *
 * Iniatialize disk->capacity with info from drive_id
 */
static void ide_hd_init_size (struct ata_disk *disk, struct drive_id_t *drive_id) {

	int hpa;


	hpa = hpa_support(drive_id);

	if (lba48_support(drive_id)) {
		disk->capabilities |= LBA_48;
		disk->capacity = drive_id->lba_capacity_2;
		if (hpa)
			check_hpa(disk, drive_id);
	}
	else if ((drive_id->capability & 2) && lba_capacity_is_ok(drive_id)) {
		disk->capabilities |= LBA_28;
		disk->capacity = drive_id->lba_capacity;
		if (hpa)
			check_hpa(disk, drive_id);
	}
	else {
		/* No LBA: sectors are addressed by CHS */
		if (drive_id->cur_cyls == 0) {
			disk->cyls = drive_id->cyls;
			disk->heads = drive_id->heads;
			disk->sectors = drive_id->sectors;
		}
		else {
			disk->cyls = drive_id->cur_cyls;
			disk->heads = drive_id->cur_heads;
			disk->sectors = drive_id->cur_sectors;
		}
		disk->capacity = (u32)disk->cyls * disk->heads * disk->sectors;
	}

}










/*
 * extended_part
 *
 * Register some informations about extended partitions
 *
 */
/* begin: this table's sector; part: where the extended partition starts
   (the next table is relative to that, a partition to its own table) */
static void extended_part (struct ata_disk *disk, u32 begin, u32 part) {

	u32				i;
	u16				*tmp;
	u16				base = ata_controller[disk->controller].io_base;
	u8					cyl_LSB, cyl_MSB;
	struct chs_t	chs;
	struct partition_table_t *partition_table;


	#ifdef DEBUG_IDE_PART
		printf_bochs("Entering extended_part() with begin=%u, part=%u\n", (unsigned)begin, (unsigned)part);
	#endif

	tmp = malloc(512);
	if (tmp == NULL) {
		dprintf("Not enough memory\n");
		return;
	}

	if (disk->capabilities & (LBA_28 | LBA_48)) {
		chs.sector = begin & 0xff;
		cyl_LSB    = (begin >> 8) & 0xff;
		cyl_MSB    = (begin >> 16) & 0xff;
		chs.head   = ((begin >> 24) & 0xf) | 0x40;
	}
	else {
		hd_log_to_chs(disk, begin, &chs);
		cyl_LSB = chs.cylinder & 0xff;
		cyl_MSB = (chs.cylinder >> 8) & 0xff;
	}

	outportb(base + NRSECT_REG, 1);										/* Read 1 sector */
	outportb(base + SECTOR_REG, chs.sector);							/* Sector number */
	outportb(base + CYL_LSB_REG, cyl_LSB);								/* Cylinder number (LSB) */
	outportb(base + CYL_MSB_REG, cyl_MSB);								/* Cylinder number (MSB) */
	outportb(base + DRIVE_HEAD_REG, chs.head | disk->drive);		/* Head */
	outportb(base + CMD_REG, WIN_READ);									/* Read sector command */

	if ((!drive_error(disk)) && data_ready(disk)) {
		/* Data is ready, no error */
		for (i = 0 ; i < 256 ; i++) {
			*tmp = inportw(base);
			tmp++;
		}
	}
	else {
		dprintf("\nextended_part: cannot read sector %u (0x%x, 0x%x)\n",
					(unsigned)begin, inportb(base + STATUS_REG), inportb(base + ERR_REG));
		free(tmp);
		return;
	}

	tmp -= 256;
	partition_table = (struct partition_table_t *)tmp;

	/* Verify 'magic word' to know if the partition table is valid */
	if (partition_table->magic_word != 0xaa55)
		 dprintf("!");

	for (i = 0 ; i < 4 ; i++) {
		switch (partition_table->entry[i].type) {
			case 0x05: extended_part(disk, partition_table->entry[i].dist_sec + part, part); break;
			case 0x0f: extended_part(disk, partition_table->entry[i].dist_sec + part, part); break;
			default:
				if (partition_table->entry[i].type != 0 && ext_no < MAX_NB_PARTITIONS) {
					disk->partition[ext_no].type  = partition_table->entry[i].type;
					disk->partition[ext_no].begin = partition_table->entry[i].dist_sec + begin;
					disk->partition[ext_no].size  = partition_table->entry[i].size;
					dprintf("part%i ", ext_no);
					#ifdef DEBUG_IDE_PART
						printf_bochs("part%u: type=0x%x, dist_sec=%u, size=%u\n", (unsigned)i,
										partition_table->entry[i].type,
										(unsigned)partition_table->entry[i].dist_sec,
										(unsigned)partition_table->entry[i].size);
					#endif
					ext_no++;
				}
		}
	}

	free(tmp);
}










/*
 * partition_check
 *
 * Print and registers some informations about device's partitions
 *
 */
static void partition_check (struct ata_disk *disk) {

	int	i;
	u16	*tmp;
	u16	base = ata_controller[disk->controller].io_base;
	struct partition_table_t *partition_table;


	dprintf(" Partition check: ");

	tmp = malloc(512);
	if (tmp == NULL) {
		dprintf("Not enough memory\n");
		return;
	}

	outportb(base + NRSECT_REG, 1);						/* Read 1 sector */
	outportb(base + SECTOR_REG, 1);						/* Sector number */
	outportb(base + CYL_LSB_REG, 0);						/* Cylinder number (LSB) */
	outportb(base + CYL_MSB_REG, 0);						/* Cylinder number (MSB) */
	outportb(base + DRIVE_HEAD_REG, disk->drive);	/* Head 0 */
	outportb(base + CMD_REG, WIN_READ);					/* Read sector command */

	if ((!drive_error(disk)) && data_ready(disk)) {
		/* Data is ready, no error */
		for (i = 0 ; i < 256 ; i++) {
			*tmp = inportw(base);
			tmp ++;
		}
	}
	else {
		/* (tmp hasn't moved: free it as it is) */
		dprintf("cannot read sector partition table\n");
		free(tmp);
		return;
	}

	tmp -= 256;
	partition_table = (struct partition_table_t *)tmp;

	/* Verify 'magic word' to know if the partition table is valid */
	if (partition_table->magic_word == 0xaa55) {
		for (i = 0 ; i < 4 ; i++) {
			if (partition_table->entry[i].type != 0) {
				#ifdef DEBUG_IDE_PART
					printf_bochs("part%u: type=0x%x, dist_sec=%u, size=%u\n", (unsigned)i,
									partition_table->entry[i].type,
									(unsigned)partition_table->entry[i].dist_sec,
									(unsigned)partition_table->entry[i].size);
				#endif
				dprintf("part%i ", i);

				switch (partition_table->entry[i].type) {
					case 0x05:  dprintf("< ");
									extended_part(disk, partition_table->entry[i].dist_sec, partition_table->entry[i].dist_sec);
									dprintf("> ");
									break;
					case 0x0f:  dprintf("< ");
									extended_part(disk, partition_table->entry[i].dist_sec, partition_table->entry[i].dist_sec);
									dprintf("> ");
									break;
					default:
									disk->partition[i].type  = partition_table->entry[i].type;
									disk->partition[i].begin = partition_table->entry[i].dist_sec;
									disk->partition[i].size  = partition_table->entry[i].size;
									#ifdef DEBUG_IDE_PART
									printf_bochs("part%u: type=0x%x, dist_sec=%u, size=%u\n", (unsigned)i,
													partition_table->entry[i].type,
													(unsigned)partition_table->entry[i].dist_sec,
													(unsigned)partition_table->entry[i].size);
									#endif
									break;
				}
			}

		}
	}
	else {
		dprintf("Invalid signature (0x%x)", partition_table->magic_word);
	}

	dprintf("\n");

	free(tmp);
	return;

}










/*
 * ide_init
 *
 * The 'command' parameter is here to know if it is an ATA or an ATAPI device so
 * that we can register infos in the right place.
 *
 */
static void ide_init (int command, struct ata_disk *disk, struct drive_id_t *drive_id) {

	ata_controller[disk->controller].install_interrupt_handler = 1;

	if (command == ATA_IDENTIFY) {
	/* If it is an ATA device, we suppose it's a hard drive and we give it
	 * type 2 */

		disk->type = 0x02;

		/* Hard drive size */
		ide_hd_init_size(disk, drive_id);

		print_info(disk, drive_id);

		partition_check(disk);

		ext_no = 4;

	}
	else {
		/* If it is an ATAPI device, we get his type :
		 * 5 : CD-ROM or DVD-ROM
		 * 1 : IDE TAPE
		 * 0 : IDE FLOPPY (ZIP drive) */

		disk->type = (drive_id->config >> 8) & 0x1f;

		print_info(disk, drive_id);
	}

}










/*
 * detect_drive
 *
 */
static void detect_drive (struct ata_disk *disk) {

	int i;
	u16 *tmp;
	struct drive_id_t *drive_id;


	drive_id = malloc(sizeof(struct drive_id_t));
	if (drive_id == NULL) {
		printf_bochs("DISK-ATA: not enough memory !!!\n");
		return;
	}

	select_drive(disk);

	if (!drive_busy(disk)) {
		/* Send 'ATA identify' command */

		outportb(ata_controller[disk->controller].io_base + CMD_REG, ATA_IDENTIFY);
		if (!drive_busy(disk)) {
			if (data_ready(disk) && (!drive_error(disk))) {
				/* Data is ready, no error. So, let's read some words */
				tmp = (u16 *)drive_id;
				for (i = 0 ; i < 256 ; i++) {
					*tmp = inportw(ata_controller[disk->controller].io_base);
					tmp ++;
				}
				ide_init(ATA_IDENTIFY, disk, drive_id);
			}
			else {
				/* ATA_IDENTIFY didn't work. Try ATAPI_IDENTIFY */
				outportb(ata_controller[disk->controller].io_base + CMD_REG, ATAPI_IDENTIFY);
				if (!drive_busy(disk)) {
					if (data_ready(disk) && (!drive_error(disk))) {
						tmp = (u16 *)drive_id;
						for (i = 0 ; i < 256 ; i++) {
							*tmp = inportw(ata_controller[disk->controller].io_base);
							tmp ++;
						}
						ide_init(ATAPI_IDENTIFY, disk, drive_id);
					}
				}
				else {
					#ifdef DEBUG_IDE_DETECT
						dprintf("ATA-DEBUG: drive is still busy !!!\n");
					#endif
				}
			}
		}
		else {
			#ifdef DISK_ATA_DEBUG
				dprintf("ATA-DEBUG: drive is still busy !!!\n");
			#endif
		}
	}

	free(drive_id);

}










/*
 * probe_controller
 *
 * Returns 1 if the controller answers, else 0
 *
 */
int probe_controller(struct ata_controller_t *controller) {

	u8 res1, res2;


	if (controller->io_base == 0) return 0;

	#ifdef DEBUG_IDE_DETECT
		printf_bochs("DISK-ATA: Trying to find an IDE controller at 0x%x...\n",
						(unsigned)controller->io_base);
	#endif

/*	res1 = inportb(disk->io_base + NRSECT_REG);
	res2 = inportb(disk->io_base + SECTOR_REG);*/

/*	printf("\nres1=0x%x, res2=0x%x    0x%x   0x%x\n", res1, res2, inportb(0x1f2),
inportb(0x1f3));*/

	outportb(controller->io_base + NRSECT_REG, 0x55);
	outportb(controller->io_base + SECTOR_REG, 0xaa);

	ide_wait();

	res1 = inportb(controller->io_base + NRSECT_REG);
	res2 = inportb(controller->io_base + SECTOR_REG);

	printf("res1=0x%x, res2=0x%x\n", (unsigned)res1, (unsigned)res2);

	if ((res1 == 0x55) && (res2 == 0xaa))
		return 1;
	else
		return 0;

}










void ide_detect (void) {

	int i;


	/* We first initialize the 'ata_controller' array with default values*/

	grab_ioports(0x1f0 ,8); grab_ioports(0x3f6 ,1);
	grab_ioports(0x170 ,8); grab_ioports(0x376 ,1);

	for (i = 0 ; i < MAX_IDE_CONTROLLERS ; i++)
		memset(&ata_controller[i], 0, sizeof(struct ata_controller_t));

	for (i = 0 ; i < MAX_IDE_CONTROLLERS ; i++) {
		ata_controller[i].nb      = i;
		ata_controller[i].io_base = 0;
		ata_controller[i].controller_lock = initial_lock;
	}

	/* Standard IDE controllers */
	ata_controller[0].io_base					= 0x1f0;
	ata_controller[0].io_base2					= 0x3f6;
	ata_controller[0].irq						= 14;
	ata_controller[0].handler					= &unexpected_interrupt;
	ata_controller[1].io_base					= 0x170;
	ata_controller[1].io_base2					= 0x376;
	ata_controller[1].irq						= 15;
	ata_controller[1].handler					= &unexpected_interrupt;


	/* Primary controller master init */
	ata_controller[0].drive[MASTER].type			= 0xff;
	ata_controller[0].drive[MASTER].controller	= 00;
	ata_controller[0].drive[MASTER].drive			= 0xa0;
	ata_controller[0].drive[MASTER].capabilities	= 0;

	/* Primary controller slave init */
	ata_controller[0].drive[SLAVE].type				= 0xff;
	ata_controller[0].drive[SLAVE].controller		= 00;
	ata_controller[0].drive[SLAVE].drive			= 0xb0;
	ata_controller[0].drive[SLAVE].capabilities	= 0;

	/* Secondary controller master init */
	ata_controller[1].drive[MASTER].type			= 0xff;
	ata_controller[1].drive[MASTER].controller	= 01;
	ata_controller[1].drive[MASTER].drive			= 0xa0;
	ata_controller[1].drive[MASTER].capabilities	= 0;

	/* Secondary controller slave init */
	ata_controller[1].drive[SLAVE].type				= 0xff;
	ata_controller[1].drive[SLAVE].controller		= 01;
	ata_controller[1].drive[SLAVE].drive			= 0xb0;
	ata_controller[1].drive[SLAVE].capabilities	= 0;

	/* Disable interrupts for all controllers */
	for (i = 0 ; i < MAX_IDE_CONTROLLERS ; i++) {
		if (ata_controller[i].io_base2) {
			select_drive(&ata_controller[i].drive[0]);
			outportb(ata_controller[i].io_base2, 2);
			select_drive(&ata_controller[i].drive[1]);
			outportb(ata_controller[i].io_base2, 2);
		}
	}

/*	for (i = 0 ; i < MAX_IDE_CONTROLLERS ; i++) {
	printf("Probing ata%i...", i);
		if (probe_controller(&ata_controller[i]))
			printf("OK\n");
		else
			printf("\n");
	}*/

	#ifdef DEBUG_IDE_DETECT
		printf_bochs("ATA-DEBUG: Searching for drives on ata0-0\n");
	#endif
	detect_drive(&ata_controller[0].drive[MASTER]);
	#ifdef DEBUG_IDE_DETECT
		printf_bochs("ATA-DEBUG: Searching for drives on ata0-1\n");
	#endif
	detect_drive(&ata_controller[0].drive[SLAVE]);

	#ifdef DEBUG_IDE_DETECT
		printf_bochs("ATA-DEBUG: Searching for drives on ata1-0\n");
	#endif
	detect_drive(&ata_controller[1].drive[MASTER]);
	#ifdef DEBUG_IDE_DETECT
		printf_bochs("ATA-DEBUG: Searching for drives on ata1-1\n");
	#endif
	detect_drive(&ata_controller[1].drive[SLAVE]);

	/* Enable interrupts for all controllers */
	for (i = 0 ; i < MAX_IDE_CONTROLLERS ; i++) {
		if (ata_controller[i].io_base2) {
			select_drive(&ata_controller[i].drive[0]);
			outportb(ata_controller[i].io_base2, 0);
			select_drive(&ata_controller[i].drive[1]);
			outportb(ata_controller[i].io_base2, 0);
		}
	}
}
