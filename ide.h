
/* registers drives information */

struct ata_disk {
	char				type; 			/* 0xff: No drive
												0x82: Hard drive using LBA
												0x05: CD-ROM or DVD-ROM
												0x02: Hard drive without LBA
												0x01: IDE TAPE
												0x00: IDE FLOPPY */

	char				irq;				/* IDE controller IRQ */
	short 			capabilities;
	short 			io_base;

	/* cyls, heads and sectors are initialized only if drive has type 0x02. */
	short 			cyls; 			/* Nb of cylinders */
	short 			heads;			/* Nb of heads */
	short 			spt;				/* Nb of sectors per track */

	/* lba_sectors is initialized only if drive has type 0x82 */
	unsigned int	lba_sectors;	/* Total number of sectors */
};





/* IDE drives commands */
#define	WIN_READ 		0x20
#define	WIN_WRITE		0x30
#define	ATA_IDENTIFY	0xEC
#define	ATAPI_IDENTIFY 0xA1




/* IDE I/O ports */
#define	DATA_REG 		0x00
#define	ERR_REG        0x01   /* Read only */
#define	FEATURES_REG   0x01   /* Write only */
#define	NRSECT_REG     0x02
#define	SECTOR_REG     0x03
#define	CYL_LSB_REG    0x04
#define	CYL_MSB_REG    0x05
#define	DRIVE_HEAD_REG 0x06
#define	STATUS_REG     0x07
#define	CMD_REG        0x07




/* Status register bits */
#define	ERR_STAT 	0x01 	/* error register contains error information */
#define	INDEX_STAT	0x02 	/* disk index has just passed */
#define	ECC_STAT 	0x04 	/* Data error */
#define	DRQ_STAT 	0x08 	/* Data can be transferred */
#define	SEEK_STAT	0x10 	/* Head positioning (seek) complete */
#define	WRERR_STAT	0x20 	/* Write fault */
#define	READY_STAT	0x40 	/* Drive is ready */
#define	BUSY_STAT	0x80 	/* Drive is busy */
