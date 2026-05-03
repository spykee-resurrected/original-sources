/*
 * Copyright (c) 2008 by WaveStorm SAS
 * 
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#ifndef CONFIG_H_
#define CONFIG_H_

#define SECTOR_SIZE 64000
#define CONFIG_SIZE SECTOR_SIZE
#define CONFIG_IPC_FILE "/tmp/ipc_config"
#define CONFIG_IPC_ID 'S'

#ifndef CONFIG_MTD_DEVICE
#define CONFIG_MTD_DEVICE "/dev/mtd2"
#warning "CONFIG_MTD_DEVICE not set, setting to default"
#endif							/* CONFIG_MTD_DEVICE */

#define CONFIG_DEFAULT "/etc/default.cfg"

#define CONFIG_MNFT_PART "/dev/mtd3"
#define CONFIG_MNFT_PART_SIZE (64*1024)
#define CONFIG_MNFT_PART_OFFSET (CONFIG_MNFT_PART_SIZE/2)
/* old version was at the end */
#define CONFIG_MNFT_PART_LEGACY_SIZE 128
#define CONFIG_MNFT_DATA_SIZE (CONFIG_MNFT_PART_SIZE-CONFIG_MNFT_PART_OFFSET-CONFIG_MNFT_PART_LEGACY_SIZE)
#endif							/*CONFIG_H_ */
