/*
 * drivers/ide/ide.h
 *
 * Written by Gregory 'GaLi' Cavelier
 *
 * NOTE: parts of this code are adapted from Linux
 */



#include "io.h"
#include "os.h"
#include "diag.h"
#include "vfs/vfs.h"
#include "block.h"
#include "errno.h"
#include "locks.h"
#include "types.h"
#include "malloc.h"
#include "string.h"
#include "threads.h"





/* (qemu needs the longer wait: with 1000 polls the sector reads fail) */
/* #define USE_BOCHS			1 */



/* #define DISK_ATA_DEBUG */
/* #define DEBUG_IDE_PART */
/* #define DEBUG_IDE_READ */
/* #define DEBUG_IDE_REQUEST */
/* #define DEBUG_IDE_SEND_COMMAND */
/* #define DEBUG_IDE_DETECT */



#ifdef USE_BOCHS
	#define WAIT_TIMEOUT	1000
#else
	#define WAIT_TIMEOUT	70000
#endif



#define MASTER	0
#define SLAVE	1



#define MAX_NB_PARTITIONS		10
#define MAX_IDE_CONTROLLERS	2





/* Disk capabilities */
#define DWORD_IO		1
#define LBA_28			2
#define LBA_48			4
#define MULT_SECT		8




/* 'cmd' parameter for ide_send_command */
#define CMD_READ	0
#define CMD_WRITE	1




typedef void interrupt_handler_t(int nb);





struct partition_t {
	u8		type;
	u8		reserved[3];
	u32	begin;	/* Partition first logical sector */
	u32	size;		/* Partition size (number of sectors) */
};






/* Store drive information */
struct ata_disk {
	u8		type;				/* 0xff: No drive
									0x82: Hard drive using LBA (or LBA_48)
									0x05: CD-ROM or DVD-ROM
									0x02: Hard drive without LBA
									0x01: IDE TAPE
									0x00: IDE FLOPPY */

	u8		drive;			/* MASTER = 0xa0, SLAVE = 0xb0 */
	u16	controller;		/* ATA controller on which the drive is */

	/* cyls, heads and sectors are initialized only if drive has type 0x02. */
	u16	cyls;				/* Nb of cylinders */
	u16	heads;			/* Nb of heads */
	u16	sectors;			/* Nb of sectors per track */

	u16	capabilities;

	unsigned long long	capacity;	/* Total number of sectors */

	struct partition_t	partition[MAX_NB_PARTITIONS];
};






struct ide_req_t {
	struct ata_disk		*disk;
	u32						cmd;
	unsigned long long	sector;
	u32						nb_sectors;
	char						*buffer;
	char						*tmp_buffer;
	thread_num				sender;
	u32						errors;
	u32						nb_done;
	struct ide_req_t		*next;
	struct ide_req_t		*prev;
};






/* Strore controller information */
struct ata_controller_t {
	u16						io_base;			/* I/O base register */
	u16						io_base2;		/* Alternate status register */
	u8							irq;				/* ATA controller IRQ */
	u8							install_interrupt_handler;
	u16						nb;				/* To know controller number (0, 1, ...) */
	interrupt_handler_t	*handler;
	lock						controller_lock;
	struct ide_req_t		*ide_req;		/* List with pending requests */
	struct ide_req_t		*current_req;
	struct ata_disk		drive[2];
};






struct drive_id_t {
	u16 config;				/* General configuration (obselete) */
	u16 cyls;				/* Number of cylinders */
	u16 reserved2;			/* Specific configuration */
	u16 heads;				/* Number of logical heads */
	u16 track_bytes;		/* Obsolete */
	u16 sector_bytes;		/* Obsolete */
	u16 sectors;			/* Number of logical sectors per logical track */
	u16 vendor0;			/* vendor unique */
	u16 vendor1;			/* vendor unique */
	u16 vendor2;			/* vendor unique */
	char serial_no[20];	/* Serial number */
	u16 buf_type;			/* Obsolete */
	u16 buf_size;			/* 512 byte increments; 0 = not_specified */
	u16 ecc_bytes;			/* Obsolete */
	char fw_rev[8];		/* Firmware revision */
	char model[40];		/* Model number */
	u8  max_mulsect;		/* read/write multiple support */
	u8  vendor3;			/* vendor unique */
	u16 dword_io;			/* 0 = not_implemented; 1 = implemented */
	u8  vendor4;			/* vendor unique */
	u8  capability;		/* bits 0:DMA  1:LBA  2:IORDYsw  3:IORDYsup */
	u16 reserved50;		/* reserved (word 50) */
	u8  vendor5;			/* vendor unique */
	u8  tPIO;				/* 0=slow, 1=medium, 2=fast */
	u8  vendor6;			/* vendor unique */
	u8  tDMA;				/* DMA speed ; 0=slow, 1=medium, 2=fast */
	u16 field_valid;		/* bits 0:cur_ok 1:eide_ok */
	u16 cur_cyls;			/* Current number of cylinders */
	u16 cur_heads;			/* Current number of heads */
	u16 cur_sectors;		/* Current number of sectors per track */
	u16 cur_capacity0;	/* Number of logical sectors */
	u16 cur_capacity1;	/* 2 words, misaligned int */
	u8  multsect;			/*  */
	u8  multsect_valid;	/* If bit0==1 then multsect is valid */
	u32 lba_capacity;		/* Total number of sectors */
	u16 dma_1word;			/* single-word DMA info */
	u16 dma_mword;			/* multiple-word dma info */
	u16 eide_pio_modes;	/* bits 0:mode3 1:mode4 */
	u16 eide_dma_min;		/* min mword dma cycle time (ns) */
	u16 eide_dma_time;	/* recommended mword dma cycle time (ns) */
	u16 eide_pio;			/* min cycle time (ns), no IORDY */
	u16 eide_pio_iordy;	/* min cycle time (ns), with IORDY */
	u16 word69;
	u16 word70;
	u16 word71;
	u16 word72;
	u16 word73;
	u16 word74;
	u16 word75;
	u16 word76;
	u16 word77;
	u16 word78;
	u16 word79;
	u16 word80;
	u16 word81;
	u16 command_set_1;	/* 15: Obsolete
									14: NOP command
									13: READ_BUFFER
									12: WRITE BUFFER
									11: Obsolete
									10: Host Protected Area
									09: DEVICE Reset
									08: SERVICE Interrupt
									07: Release Interrupt
									06: look-ahead
									05: write cache
									04: PACKET Command
									03: Power Management Feature Set
									02: Removable Feature Set
									01: Security Feature Set
									00: SMART Feature Set */

	u16 command_set_2;	/* 15: Shall be ZERO
									14: Shall be ONE
									13: FLUSH CACHE EXT
									12: FLUSH CACHE
									11: Device Configuration Overlay
									10: 48-bit Address Feature Set
									09: Automatic Acoustic Management
									08: SET MAX security
									07: reserved 1407DT PARTIES
									06: SetF sub-command Power-Up
									05: Power-Up in Standby Feature Set
									04: Removable Media Notification
									03: APM Feature Set
									02: CFA Feature Set
									01: READ/WRITE DMA QUEUED
									00: Download MicroCode */

	u16 word84;
	u16 cfs_enable_1;		/* 15: Obsolete
									14: NOP command
									13: READ_BUFFER
									12: WRITE BUFFER
									11: Obsolete
									10: Host Protected Area
									09: DEVICE Reset
									08: SERVICE Interrupt
									07: Release Interrupt
									06: look-ahead
									05: write cache
									04: PACKET Command
									03: Power Management Feature Set
									02: Removable Feature Set
									01: Security Feature Set
									00: SMART Feature Set */

	u16 cfs_enable_2;		/* 15: Shall be ZERO
									14: Shall be ONE
									13: FLUSH CACHE EXT
									12: FLUSH CACHE
									11: Device Configuration Overlay
									10: 48-bit Address Feature Set
									09: Automatic Acoustic Management
									08: SET MAX security
									07: reserved 1407DT PARTIES
									06: SetF sub-command Power-Up
									05: Power-Up in Standby Feature Set
									04: Removable Media Notification
									03: APM Feature Set
									02: CFA Feature Set
									01: READ/WRITE DMA QUEUED
									00: Download MicroCode */

	u16 word87;
	u16 dma_ultra;
	u16 word89;
	u16 word90;
	u16 word91;
	u16 word92;
	u16 word93;
	u16 word94;
	u16 word95;
	u16 word96;
	u16 word97;
	u16 word98;
	u16 word99;
	unsigned long long lba_capacity_2;/* 48-bit total number of sectors */
	u16 word104;
	u16 word105;
	u16 word106;
	u16 word107;
	u16 word108;
	u16 word109;
	u16 word110;
	u16 word111;
	u16 word112;
	u16 word113;
	u16 word114;
	u16 word115;
	u16 word116;
	u16 word117;
	u16 word118;
	u16 word119;
	u16 word120;
	u16 word121;
	u16 word122;
	u16 word123;
	u16 word124;
	u16 word125;
	u16 word126;
	u16 word127;
	u16 security;			/* bits 0:support 1:enable 2:locked 3:frozen */
	u16 reserved[127];
};




struct partition_table_entry {	/* 16 bytes */
	u8  boot;				/* Indicates if partition is bootable */
	u8  begin_head;		/* Partition first head */
	u16 begin_sec_cyl;	/* Partition first sector and cylinder */
	u8  type;				/* Partition type */
	u8  end_head;			/* Partition last head */
	u16 end_sec_cyl;		/* Partition last sector and cylinder */
	u32 dist_sec;			/* 1st sector distance */
	u32 size;				/* Partition size (number of sectors) */
};




/* #pragma push(pack) seems not to work on FreeBSD... */
struct partition_table_t {
	u8 nop[446];
	struct partition_table_entry entry[4];
	u16 magic_word;
} __attribute__((packed));




struct chs_t {
	u16 cylinder;
	u8  head;
	u8  sector;
};






/* IDE drives commands */
#define	WIN_READ			0x20
#define	WIN_WRITE		0x30
#define	ATA_IDENTIFY	0xEC
#define	ATAPI_IDENTIFY	0xA1




/* IDE I/O ports */
#define	DATA_REG			0x00
#define	ERR_REG			0x01	/* Read only */
#define	FEATURES_REG	0x01	/* Write only */
#define	NRSECT_REG		0x02	/* Sector count */
#define	SECTOR_REG		0x03	/* Sector number */
#define	CYL_LSB_REG		0x04	/* Cylinder low */
#define	CYL_MSB_REG		0x05	/* Cylinder high */
#define	DRIVE_HEAD_REG	0x06
#define	STATUS_REG		0x07	/* Primary status */
#define	CMD_REG			0x07




/* Status register bits */
#define	ERR_STAT		0x01	/* error register contains error information */
#define	INDEX_STAT	0x02	/* disk index has just passed */
#define	ECC_STAT		0x04	/* Data error */
#define	DRQ_STAT		0x08	/* Data can be transferred */
#define	SEEK_STAT	0x10	/* Head positioning (seek) complete */
#define	WRERR_STAT	0x20	/* Write fault */
#define	READY_STAT	0x40	/* Drive is ready */
#define	BUSY_STAT	0x80	/* Drive is busy */






/* Global variables */
extern struct ata_controller_t ata_controller[MAX_IDE_CONTROLLERS];

/* The driver's main thread, and the VFS it registers partitions with */
extern thread_num ata_main_thread;
extern thread_num vfs;
extern lock ide_lock;



/* Functions declaration */

void	CMD_READ_handler (int controller_nb);

u32	data_ready (struct ata_disk *disk);
void	del_current_request (int controller_nb);
u32	drive_busy (struct ata_disk *disk);
u32	drive_ready (struct ata_disk *disk);
u8		drive_error (struct ata_disk *disk);
void	hd_log_to_chs (struct ata_disk *disk, int log, struct chs_t *chs);
void	ide_detect (void);
int	probe_controller(struct ata_controller_t *controller);
void	ide_interrupt_handler (struct ata_controller_t *controller);
void	add_request (struct ide_req_t *req);
void	ide_read (thread_num sender, struct block_request *block_req);
void	ide_send_command (struct ata_disk *disk, int cmd, unsigned long long sector, int nrsectors);
void	ide_wait (void);
void	ide_write (thread_num sender, struct block_request *block_req);
void	select_drive(struct ata_disk *disk);
void	unexpected_interrupt (int controller_nb);



/* Functions declared in ide_hd.c */
unsigned long long read_native_max_address_ext (void);
u32 read_native_max_address (void);
