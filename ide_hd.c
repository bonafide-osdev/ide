/* IDE hard drive driver */

#include "os.h"
#include "ide.h"





/*
 * Get drive maximum capacity
 */
static unsigned long long read_native_max_address_ext (void) {

	return 0;

}






/*
 * Get drive maximum capacity
 */
static u32 read_native_max_address (void) {

	return 0;

}






/*
 *
 */
void check_hpa (struct ata_disk *disk, struct drive_id_t *drive_id) {

	unsigned long long	max_capacity;


	if (lba48_support(drive_id))
		max_capacity = read_native_max_address_ext();
	else
		max_capacity = read_native_max_address();

	if (max_capacity <= disk->capacity)
		return;

	/* Host protected area !!! */

	

}






/*
 *
 */
int hpa_support (struct drive_id_t *drive_id) {

	if ((drive_id->command_set_1 & 0x400) && (drive_id->cfs_enable_1 & 0x400))
		return 1;
	else
		return 0;

}






/*
 *
 */
int lba48_support (struct drive_id_t *drive_id) {

	if ((drive_id->command_set_2 & 0x400) && (drive_id->cfs_enable_2 & 0x400))
		return 1;
	else
		return 0;

}






/*
 * ide_hd_init_size
 *
 * Iniatialize disk->lba_sectors with info from drive_id
 */
void ide_hd_init_size (struct ata_disk *disk, struct drive_id_t *drive_id) {

	int hpa;


	hpa = hpa_support(drive_id);

	if (lba48_support(drive_id)) {
		disk->lba48_capacity = drive_id->lba_capacity_2;
		if (hpa)
			check_hpa(disk, drive_id);
	}

}
