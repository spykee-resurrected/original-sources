/* Video-to-USB Bridge Driver for OmniVision OV530
 *
 * Copyright (c) 1999-2004 Mark W. McClelland
 * Support for OV530+OV7710 Copyright (c) 2006 Fylood
 * Support for OV530+OV6680 Copyright (c) 2007 Denny
 * Copyright 1998-2000 OmniVision Technologies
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

#include <linux/config.h>

#if defined(OUTSIDE_KERNEL)
#if defined(CONFIG_MODVERSIONS) && !defined(MODVERSIONS)
#define MODVERSIONS
#endif

#include <linux/version.h>

#ifdef MODVERSIONS
#include <linux/modversions.h>
#endif
#else
#include <linux/version.h>
#endif

#include <linux/module.h>
#include <linux/init.h>
#include <linux/vmalloc.h>
#include <linux/slab.h>
#include <linux/ctype.h>
#include <linux/pagemap.h>
#include <asm/semaphore.h>
#include <asm/processor.h>

/* 2.4.18+/2.5.5+ forward-compatibility; for page_address() */
#include <linux/mm.h>

#include "ov530.h"

/*
 * Version Information
 */
#define DRIVER_VERSION "ov530+ov7670-V1.1"
#define EMAIL "mark@alpha.dyndns.org, joerg@heckenbach-aw.de"
#define DRIVER_AUTHOR "Mark McClelland <mark@alpha.dyndns.org> & Bret Wallach \
	& Orion Sky Lawlor <olawlor@acm.org> & Kevin Moore & Charl P. Botha \
	<cpbotha@ieee.org> & Claudio Matsuoka <claudio@conectiva.com> &\
	Joerg Heckenbach <joerg@heckenbach-aw.de>"
#define DRIVER_DESC "ov530 USB Camera Driver"

#define OV511_I2C_RETRIES 6
#define ENABLE_Y_QUANTABLE 1
#define ENABLE_UV_QUANTABLE 1

#define OV511_MAX_UNIT_VIDEO 16

#define MAX_FRAME_SIZE(w, h) ((w) * (h) * 3 / 2)

#define MAX_DATA_SIZE(w, h) (MAX_FRAME_SIZE(w, h) + sizeof(struct timeval))

/* Max size * bytes per YUV420 pixel (1.5) + one extra isoc frame for safety */
#define MAX_RAW_DATA_SIZE(w, h) ((w) * (h) * 3 / 2 + 1024)

#define FATAL_ERROR(rc) ((rc) < 0 && (rc) != -EPERM)

static int init_sensor_vga_7670(struct usb_ov511 *ov);
static int init_sensor_qvga_7670(struct usb_ov511 *ov);
static int init_sensor_176x144_7670(struct usb_ov511 *ov);

/**********************************************************************
 * Module Parameters
 * (See ov51x.txt for detailed descriptions of these)
 **********************************************************************/

/* These variables (and all static globals) default to zero */
static int autobright = 1;
static int autogain = 1;
static int autoexp = 1;
static int cams = 1;
static int testpat;
static int dumppix;
/* 1 => auto, 0 => user control */
static int led = 1;
static int dump_bridge;
static int dump_sensor;
static int printph;
static int phy = 0x1f;
static int phuv = 0x05;
static int pvy = 0x06;
static int pvuv = 0x06;
static int qhy = 0x14;
static int qhuv = 0x03;
static int qvy = 0x04;
static int qvuv = 0x04;
static int lightfreq;
static int bandingfilter;
static int clockdiv = -1;
static int packetsize = -1;
static int framedrop = -1;
static int framerate = -1;
static int jpeginfo = 1;
static int fastset;
static int force_palette;
static int backlight;
static int unit_video[OV511_MAX_UNIT_VIDEO];
static int remove_zeros;
static int mirror;

static int mk = 0;		//(open,ioctl:CAPTURE)
static int semfnum = 0;		//
static int datacount = 0;	//move_data use it to exit

#define Set_Bright      _IOW('u',100,int)
#define Set_Jpegrate    _IOW('u',101,int)
#define Set_Contrast    _IOW('u',102,int)
#define Set_Saturation  _IOW('u',103,int)
#define Set_VGA         _IOW('u',104,int)
#define Set_QVGA        _IOW('u',105,int)
#define Set_SENSER_BF   _IOWR('u',106,struct ovsensor_bf)
#define Set_Led         _IOW('u',107,int)
#define Set_CIF 		_IOW('u',110,int)
#define Set_QCIF  		_IOW('u',111,int)
#define Set_QQVGA  		_IOW('u',112,int)

MODULE_AUTHOR(DRIVER_AUTHOR);
MODULE_DESCRIPTION(DRIVER_DESC);
MODULE_LICENSE("GPL");

module_param(led, int, 0);


/**********************************************************************
 * Miscellaneous Globals
 **********************************************************************/

/* 2.2.x compatibility */

static struct usb_driver ov511_driver;

static struct ov51x_decomp_ops *ov511_decomp_ops;
static struct ov51x_decomp_ops *ov511_mmx_decomp_ops;
static struct ov51x_decomp_ops *ov518_decomp_ops;
static struct ov51x_decomp_ops *ov518_mmx_decomp_ops;
static int
reg_w_mask(struct usb_ov511 *ov,
	   unsigned char reg, unsigned char value, unsigned char mask);
static int
i2c_w_mask(struct usb_ov511 *ov,
	   unsigned char reg, unsigned char value, unsigned char mask);
/* Number of times to retry a failed I2C transaction. Increase this if you
 * are getting "Failed to read sensor ID..." */
static int i2c_detect_tries = 10;


static struct usb_device_id device_table[] = {
	{USB_DEVICE(VEND_OMNIVISION, PROD_OV4519)},
	{}			/* Terminating entrly */
};

MODULE_DEVICE_TABLE(usb, device_table);

static unsigned char yQuanTable511[] = OV511_YQUANTABLE;
static unsigned char uvQuanTable511[] = OV511_UVQUANTABLE;
static unsigned char yQuanTable518[] = OV518_YQUANTABLE;
static unsigned char uvQuanTable518[] = OV518_UVQUANTABLE;

/**********************************************************************
 * Symbolic Names
 **********************************************************************/

/* Known OV511-based cameras */
static struct symbolic_list camlist[] = {
	{0, "Generic Camera (no ID)"},
	{1, "Mustek WCam 3X"},
	{3, "D-Link DSB-C300"},
	{4, "Generic OV511/OV7610"},
	{5, "Puretek PT-6007"},
	{6, "Lifeview USB Life TV (NTSC)"},
	{21, "Creative Labs WebCam 3"},
	{22, "Lifeview USB Life TV (PAL D/K+B/G)"},
	{36, "Koala-Cam"},
	{38, "Lifeview USB Life TV (PAL)"},
	{41, "Samsung Anycam MPC-M10"},
	{43, "Mtekvision Zeca MV402"},
	{46, "Suma eON"},
	{70, "Lifeview USB Life TV (PAL/SECAM)"},
	{100, "Lifeview RoboCam"},
	{102, "AverMedia InterCam Elite"},
	{112, "MediaForte MV300"},	/* or OV7110 evaluation kit */
	{134, "Ezonics EZCam II"},
	{192, "Webeye 2000B"},
	{253, "Alpha Vision Tech. AlphaCam SE"},
	{-1, NULL}
};

/* Video4Linux1 Palettes */
static struct symbolic_list v4l1_plist[] = {
	{VIDEO_PALETTE_GREY, "GREY"},
	{VIDEO_PALETTE_HI240, "HI240"},
	{VIDEO_PALETTE_RGB565, "RGB565"},
	{VIDEO_PALETTE_RGB24, "RGB24"},
	{VIDEO_PALETTE_RGB32, "RGB32"},
	{VIDEO_PALETTE_RGB555, "RGB555"},
	{VIDEO_PALETTE_YUV422, "YUV422"},
	{VIDEO_PALETTE_YUYV, "YUYV"},
	{VIDEO_PALETTE_UYVY, "UYVY"},
	{VIDEO_PALETTE_YUV420, "YUV420"},
	{VIDEO_PALETTE_YUV411, "YUV411"},
	{VIDEO_PALETTE_RAW, "RAW"},
	{VIDEO_PALETTE_YUV422P, "YUV422P"},
	{VIDEO_PALETTE_YUV411P, "YUV411P"},
	{VIDEO_PALETTE_YUV420P, "YUV420P"},
	{VIDEO_PALETTE_YUV410P, "YUV410P"},
	{-1, NULL}
};

static struct symbolic_list brglist[] = {
	{BRG_OV519, "OV519"},
	{-1, NULL}
};

/* URB error codes: */
static struct symbolic_list urb_errlist[] = {
	{-ENOSR, "Buffer error (overrun)"},
	{-EPIPE, "Stalled (device not responding)"},
	{-EOVERFLOW, "Babble (bad cable?)"},
	{-EPROTO, "Bit-stuff error (bad cable?)"},
	{-EILSEQ, "CRC/Timeout"},
	{-ETIMEDOUT, "NAK (device does not respond)"},
	{-1, NULL}
};

/**********************************************************************
 * Memory management
 **********************************************************************/
/* Here we want the physical address of the memory.
 * This is used when initializing the contents of the area.
 */
static inline unsigned long kvirt_to_pa(unsigned long adr)
{
	unsigned long kva, ret;

	kva = (unsigned long)page_address(vmalloc_to_page((void *)adr));
	kva |= adr & (PAGE_SIZE - 1);	/* restore the offset */
	ret = __pa(kva);
	return ret;
}

static void *rvmalloc(unsigned long size)
{
	void *mem;
	unsigned long adr;

	size = PAGE_ALIGN(size);
	mem = vmalloc_32(size);
	if (!mem)
		return NULL;

	memset(mem, 0, size);	/* Clear the ram out, no junk to the user */
	adr = (unsigned long)mem;
	while (size > 0) {
		SetPageReserved(vmalloc_to_page((void *)adr));
		adr += PAGE_SIZE;
		size -= PAGE_SIZE;
	}

	return mem;
}

static void rvfree(void *mem, unsigned long size)
{
	unsigned long adr;

	if (!mem)
		return;

	adr = (unsigned long)mem;
	while ((long)size > 0) {
		ClearPageReserved(vmalloc_to_page((void *)adr));
		adr += PAGE_SIZE;
		size -= PAGE_SIZE;
	}
	vfree(mem);
}

/**********************************************************************
 *
 * Register I/O
 *
 **********************************************************************/

/* Write an OV51x register */
static int reg_w(struct usb_ov511 *ov, unsigned char reg, unsigned char value)
{
	int rc;
	unsigned char request = 0;

	PDEBUG(5, "0x%02X:0x%02X", reg, value);

	down(&ov->cbuf_lock);
	ov->cbuf[0] = value;

	switch (ov->bclass) {
	case BCL_OV519:
		request = 1;
		break;
	}

	rc = usb_control_msg(ov->dev,
			     usb_sndctrlpipe(ov->dev, 0), request /* REG_IO */ ,
			     USB_TYPE_VENDOR | USB_RECIP_DEVICE,
			     0, (__u16) reg, &ov->cbuf[0], 1, HZ);
	up(&ov->cbuf_lock);

	if (rc < 0)
		err("reg write: error %d: %s", rc, symbolic(urb_errlist, rc));

	return rc;
}

/* Read from an OV51x register */
/* returns: negative is error, pos or zero is data */
static int reg_r(struct usb_ov511 *ov, unsigned char reg)
{
	int rc;
	unsigned char request = 0;

	down(&ov->cbuf_lock);

	switch (ov->bclass) {
	case BCL_OV519:
		request = 1;
		break;
	}

	rc = usb_control_msg(ov->dev,
			     usb_rcvctrlpipe(ov->dev, 0), request /* REG_IO */ ,
			     USB_DIR_IN | USB_TYPE_VENDOR | USB_RECIP_DEVICE,
			     0, (__u16) reg, &ov->cbuf[0], 1, HZ);

	if (rc < 0) {
		err("reg read: error %d: %s", rc, symbolic(urb_errlist, rc));
	} else {
		rc = ov->cbuf[0];
		PDEBUG(5, "0x%02X:0x%02X", reg, ov->cbuf[0]);
	}

	up(&ov->cbuf_lock);

	return rc;
}

/*
 * Writes bits at positions specified by mask to an OV51x reg. Bits that are in
 * the same position as 1's in "mask" are cleared and set to "value". Bits
 * that are in the same position as 0's in "mask" are preserved, regardless
 * of their respective state in "value".
 */
static int
reg_w_mask(struct usb_ov511 *ov,
	   unsigned char reg, unsigned char value, unsigned char mask)
{
	int ret;
	unsigned char oldval, newval;

	if (mask == 0xff) {
		newval = value;
	} else {
		ret = reg_r(ov, reg);
		if (ret < 0)
			return ret;

		oldval = (unsigned char)ret;
		oldval &= (~mask);	/* Clear the masked bits */
		value &= mask;	/* Enforce mask on value */
		newval = oldval | value;	/* Set the desired bits */
	}

	return (reg_w(ov, reg, newval));
}

/*
 * Writes bits at positions specified by bitaddr to an OV51x reg. The addressed
 * bit is set if value = 1 and clear if value = 0.
 */
static int
reg_setbit(struct usb_ov511 *ov,
	   unsigned char reg, unsigned char value, unsigned char bitaddr)
{
	int ret;

	ret = reg_r(ov, reg);

	if (ret < 0)
		return ret;

	return (reg_w
		(ov, reg,
		 ((unsigned char)ret & ~(1 << bitaddr)) | (value
							   ? (1 << bitaddr) :
							   0)));
}

/*
 * Writes multiple (n) byte value to a single register. Only valid with certain
 * registers (0x30 and 0xc4 - 0xce).
 */
static int
ov518_reg_w32(struct usb_ov511 *ov, unsigned char reg, u32 val, int n)
{
	int rc;

	PDEBUG(5, "0x%02X:%7d, n=%d", reg, val, n);

	down(&ov->cbuf_lock);

	*((u32 *) ov->cbuf) = __cpu_to_le32(val);

	rc = usb_control_msg(ov->dev,
			     usb_sndctrlpipe(ov->dev, 0), 1 /* REG_IO */ ,
			     USB_TYPE_VENDOR | USB_RECIP_DEVICE,
			     0, (__u16) reg, ov->cbuf, n, HZ);
	up(&ov->cbuf_lock);

	if (rc < 0)
		err("reg write multiple: error %d: %s", rc,
		    symbolic(urb_errlist, rc));

	return rc;
}

static int ov511_upload_quan_tables(struct usb_ov511 *ov)
{
	unsigned char *pYTable = yQuanTable511;
	unsigned char *pUVTable = uvQuanTable511;
	unsigned char val0, val1;
	int i, rc, reg = R511_COMP_LUT_BEGIN;

	PDEBUG(4, "Uploading quantization tables");

	for (i = 0; i < OV511_QUANTABLESIZE / 2; i++) {
		if (ENABLE_Y_QUANTABLE) {
			val0 = *pYTable++;
			val1 = *pYTable++;
			val0 &= 0x0f;
			val1 &= 0x0f;
			val0 |= val1 << 4;
			rc = reg_w(ov, reg, val0);
			if (rc < 0)
				return rc;
		}

		if (ENABLE_UV_QUANTABLE) {
			val0 = *pUVTable++;
			val1 = *pUVTable++;
			val0 &= 0x0f;
			val1 &= 0x0f;
			val0 |= val1 << 4;
			rc = reg_w(ov, reg + OV511_QUANTABLESIZE / 2, val0);
			if (rc < 0)
				return rc;
		}

		reg++;
	}

	return 0;
}

/* OV518 quantization tables are 8x4 (instead of 8x8) */
static int ov518_upload_quan_tables(struct usb_ov511 *ov)
{
	unsigned char *pYTable = yQuanTable518;
	unsigned char *pUVTable = uvQuanTable518;
	unsigned char val0, val1;
	int i, rc, reg = R511_COMP_LUT_BEGIN;

	PDEBUG(4, "Uploading quantization tables");

	for (i = 0; i < OV518_QUANTABLESIZE / 2; i++) {
		if (ENABLE_Y_QUANTABLE) {
			val0 = *pYTable++;
			val1 = *pYTable++;
			val0 &= 0x0f;
			val1 &= 0x0f;
			val0 |= val1 << 4;
			rc = reg_w(ov, reg, val0);
			if (rc < 0)
				return rc;
		}

		if (ENABLE_UV_QUANTABLE) {
			val0 = *pUVTable++;
			val1 = *pUVTable++;
			val0 &= 0x0f;
			val1 &= 0x0f;
			val0 |= val1 << 4;
			rc = reg_w(ov, reg + OV518_QUANTABLESIZE / 2, val0);
			if (rc < 0)
				return rc;
		}

		reg++;
	}

	return 0;
}

static int ov51x_reset(struct usb_ov511 *ov, unsigned char reset_type)
{
	int rc = -1;

	if (ov->bclass == BCL_OV519) {
		//~~~
		PDEBUG(1, "Reset: type=0x0f");
		switch (reset_type) {
		case OV511_RESET_NOREGS:
			rc = reg_w(ov, OV519_SYS_RESET1, 0x0f);
//                      rc = reg_w(ov, OV519_SYS_RESET0, 0xdc);
//                      rc = reg_w(ov, OV519_SYS_RESET0, 0);
			rc = reg_w(ov, OV519_SYS_RESET1, 0);
			break;
		}
	} else {

		PDEBUG(4, "Reset: type=0x%02X", reset_type);

		rc = reg_w(ov, R51x_SYS_RESET, reset_type);
		rc = reg_w(ov, R51x_SYS_RESET, 0);
	}
	if (rc < 0)
		err("reset: command failed");

	return rc;
}

/**********************************************************************
 *
 * Low-level I2C I/O functions
 *
 **********************************************************************/

/* NOTE: Do not call this function directly!
 * The OV518 I2C I/O procedure is different, hence, this function.
 * This is normally only called from i2c_w(). Note that this function
 * always succeeds regardless of whether the sensor is present and working.
 */
static int
ov518_i2c_write_internal(struct usb_ov511 *ov,
			 unsigned char reg, unsigned char value)
{
	int rc;

	PDEBUG(5, "0x%02X:0x%02X", reg, value);

	/* Select camera register */
	rc = reg_w(ov, R51x_I2C_SADDR_3, reg);
	if (rc < 0)
		return rc;

	/* Write "value" to I2C data port of OV511 */
	rc = reg_w(ov, R51x_I2C_DATA, value);
	if (rc < 0)
		return rc;

	/* Initiate 3-byte write cycle */
	rc = reg_w(ov, R518_I2C_CTL, 0x01);
	if (rc < 0)
		return rc;

	return 0;
}

/* NOTE: Do not call this function directly!
 * The OV518 I2C I/O procedure is different, hence, this function.
 * This is normally only called from i2c_r(). Note that this function
 * always succeeds regardless of whether the sensor is present and working.
 */
static int ov518_i2c_read_internal(struct usb_ov511 *ov, unsigned char reg)
{
	int rc, value;

	/* Select camera register */
	rc = reg_w(ov, R51x_I2C_SADDR_2, reg);
	if (rc < 0)
		return rc;

	/* Initiate 2-byte write cycle */
	rc = reg_w(ov, R518_I2C_CTL, 0x03);
	if (rc < 0)
		return rc;

	/* Initiate 2-byte read cycle */
	rc = reg_w(ov, R518_I2C_CTL, 0x05);
	if (rc < 0)
		return rc;

	value = reg_r(ov, R51x_I2C_DATA);

	PDEBUG(5, "0x%02X:0x%02X", reg, value);

	return value;
}

/* returns: negative is error, pos or zero is data */
static int i2c_r(struct usb_ov511 *ov, unsigned char reg)
{
	int rc;

	down(&ov->i2c_lock);

	switch (ov->bclass) {
	case BCL_OV519:
		rc = ov518_i2c_read_internal(ov, reg);
		break;
	default:
		err("i2c_r: Invalid bridge class");
		rc = -EINVAL;
	}
	up(&ov->i2c_lock);

	return rc;
}

static int i2c_w(struct usb_ov511 *ov, unsigned char reg, unsigned char value)
{
	int rc;

	down(&ov->i2c_lock);

	switch (ov->bclass) {
	case BCL_OV519:
		rc = ov518_i2c_write_internal(ov, reg, value);
		break;
	default:
		err("ic2_w: Invalid bridge class");
		rc = -EINVAL;
	}

	up(&ov->i2c_lock);

	return rc;
}

/* Do not call this function directly! */
static int
ov51x_i2c_write_mask_internal(struct usb_ov511 *ov,
			      unsigned char reg,
			      unsigned char value, unsigned char mask)
{
	int rc;
	unsigned char oldval, newval;

	if (mask == 0xff) {
		newval = value;
	} else {
		switch (ov->bclass) {
		case BCL_OV519:
			rc = ov518_i2c_read_internal(ov, reg);
			break;
		default:
			err("ov51x_i2c_write_mask_internal: Invalid bridge class");
			rc = -EINVAL;
		}
		if (rc < 0)
			return rc;

		oldval = (unsigned char)rc;
		oldval &= (~mask);	/* Clear the masked bits */
		value &= mask;	/* Enforce mask on value */
		newval = oldval | value;	/* Set the desired bits */
	}

	switch (ov->bclass) {
	case BCL_OV519:
		return (ov518_i2c_write_internal(ov, reg, newval));
		break;
	default:
		return -EINVAL;
	}
}

/* Writes bits at positions specified by mask to an I2C reg. Bits that are in
 * the same position as 1's in "mask" are cleared and set to "value". Bits
 * that are in the same position as 0's in "mask" are preserved, regardless
 * of their respective state in "value".
 */
static int
i2c_w_mask(struct usb_ov511 *ov,
	   unsigned char reg, unsigned char value, unsigned char mask)
{
	int rc;

	down(&ov->i2c_lock);
	rc = ov51x_i2c_write_mask_internal(ov, reg, value, mask);
	up(&ov->i2c_lock);

	return rc;
}

/* Do not call this function directly! */
static int
ov51x_i2c_setbit_internal(struct usb_ov511 *ov,
			  unsigned char reg,
			  unsigned char value, unsigned char bitaddr)
{
	int rc;
	unsigned char newval;

	switch (ov->bclass) {
	case BCL_OV519:
		rc = ov518_i2c_read_internal(ov, reg);
		break;
	default:
		err("ov51x_i2c_setbit_internal: Invalid bridge class");
		rc = -EINVAL;
	}
	if (rc < 0)
		return rc;

	newval = ((unsigned char)rc & ~(1 << bitaddr)) | (value ? (1 << bitaddr) : 0);	/* Set the desired bit */

	switch (ov->bclass) {
	case BCL_OV519:
		return (ov518_i2c_write_internal(ov, reg, newval));
		break;
	default:
		return -EINVAL;
	}
}

/* Writes bits at positions specified by bitaddr to an I2C reg. Bits are cleared
 * if value = 0 and set if value = 1.
 */
static int
i2c_setbit(struct usb_ov511 *ov,
	   unsigned char reg, unsigned char value, unsigned char bitaddr)
{
	int rc;

	down(&ov->i2c_lock);
	rc = ov51x_i2c_setbit_internal(ov, reg, value, bitaddr);
	up(&ov->i2c_lock);

	return rc;
}

/* Set the read and write slave IDs. The "slave" argument is the write slave,
 * and the read slave will be set to (slave + 1). ov->i2c_lock should be held
 * when calling this. This should not be called from outside the i2c I/O
 * functions.
 */
static int i2c_set_slave_internal(struct usb_ov511 *ov, unsigned char slave)
{
	int rc;

	rc = reg_w(ov, R51x_I2C_W_SID, slave);
	if (rc < 0)
		return rc;

	rc = reg_w(ov, R51x_I2C_R_SID, slave + 1);
	if (rc < 0)
		return rc;

	return 0;
}

/* Write to a specific I2C slave ID and register, using the specified mask */
static int
i2c_w_slave(struct usb_ov511 *ov,
	    unsigned char slave,
	    unsigned char reg, unsigned char value, unsigned char mask)
{
	int rc = 0;

	down(&ov->i2c_lock);

	/* Set new slave IDs */
	rc = i2c_set_slave_internal(ov, slave);
	if (rc < 0)
		goto out;

	rc = ov51x_i2c_write_mask_internal(ov, reg, value, mask);

      out:
	/* Restore primary IDs */
	if (i2c_set_slave_internal(ov, ov->primary_i2c_slave) < 0)
		err("Couldn't restore primary I2C slave");

	up(&ov->i2c_lock);
	return rc;
}

/* Read from a specific I2C slave ID and register */
static int
i2c_r_slave(struct usb_ov511 *ov, unsigned char slave, unsigned char reg)
{
	int rc;

	down(&ov->i2c_lock);

	/* Set new slave IDs */
	rc = i2c_set_slave_internal(ov, slave);
	if (rc < 0)
		goto out;

	switch (ov->bclass) {
	case BCL_OV519:
		rc = ov518_i2c_read_internal(ov, reg);
		break;
	default:
		err("i2c_r_slave: Invalid bridge class");
		rc = -EINVAL;
	}
      out:
	/* Restore primary IDs */
	if (i2c_set_slave_internal(ov, ov->primary_i2c_slave) < 0)
		err("Couldn't restore primary I2C slave");

	up(&ov->i2c_lock);
	return rc;
}

/* Sets I2C read and write slave IDs. Returns <0 for error */
static int ov51x_set_slave_ids(struct usb_ov511 *ov, unsigned char sid)
{
	int rc;

	down(&ov->i2c_lock);

//        info("ov51x_set_slave_ids");
	rc = i2c_set_slave_internal(ov, sid);
//        info("ov51x_set_slave_ids:%d",rc);
	if (rc < 0)
		goto out;

	// FIXME: Is this actually necessary?
	if (ov->bclass != BCL_OV519)
		rc = ov51x_reset(ov, OV511_RESET_NOREGS);
	if (rc < 0)
		goto out;

      out:
	up(&ov->i2c_lock);
	return rc;
}

static int write_regvals(struct usb_ov511 *ov, struct ov511_regvals *pRegvals)
{
	int rc;

	while (pRegvals->bus != OV511_DONE_BUS) {
		if (pRegvals->bus == OV511_REG_BUS) {
			if ((rc = reg_w(ov, pRegvals->reg, pRegvals->val)) < 0)
				return rc;
		} else if (pRegvals->bus == OV511_I2C_BUS) {
			if ((rc = i2c_w(ov, pRegvals->reg, pRegvals->val)) < 0)
				return rc;
		} else {
			err("Bad regval array");
			return -1;
		}
		pRegvals++;
	}
	return 0;
}

static int
write_regvals_mask(struct usb_ov511 *ov, struct ov511_regvals *pRegvals)
{
	int rc;

//        info("write_regvals_mask:%x",pRegvals->bus);
	while (pRegvals->bus != OV511_DONE_BUS) {
		if (pRegvals->bus == OV511_REG_BUS) {
//                        info("write_regvals_mask");
			if ((rc =
			     reg_w_mask(ov, pRegvals->reg, pRegvals->val,
					0xff)) < 0)
				return rc;
		} else if (pRegvals->bus == OV511_I2C_BUS) {
			if ((rc =
			     i2c_w_mask(ov, pRegvals->reg, pRegvals->val,
					0xff)) < 0)
				return rc;
		} else {
			err("Bad regval array");
			return -1;
		}
		pRegvals++;
	}
	return 0;
}

#ifdef OV511_DEBUG
static void dump_i2c_range(struct usb_ov511 *ov, int reg1, int regn)
{
	int i, rc;

	for (i = reg1; i <= regn; i++) {
		rc = i2c_r(ov, i);
		info("Sensor[0x%02X] = 0x%02X", i, rc);
	}
}

static void dump_i2c_regs(struct usb_ov511 *ov)
{
//      info("I2C REGS");
	dump_i2c_range(ov, 0x00, 0xFF);
}

static void dump_reg_range(struct usb_ov511 *ov, int reg1, int regn)
{
	int i, rc;

	for (i = reg1; i <= regn; i++) {
		rc = reg_r(ov, i);
		info("OV511[0x%02X] = 0x%02X", i, rc);
	}
}

static void ov511_dump_regs(struct usb_ov511 *ov)
{
	info("CAMERA INTERFACE REGS");
	dump_reg_range(ov, 0x10, 0x1f);
	info("DRAM INTERFACE REGS");
	dump_reg_range(ov, 0x20, 0x23);
	info("ISO FIFO REGS");
	dump_reg_range(ov, 0x30, 0x31);
	info("PIO REGS");
	dump_reg_range(ov, 0x38, 0x39);
	dump_reg_range(ov, 0x3e, 0x3e);
	info("I2C REGS");
	dump_reg_range(ov, 0x40, 0x49);
	info("SYSTEM CONTROL REGS");
	dump_reg_range(ov, 0x50, 0x55);
	dump_reg_range(ov, 0x5e, 0x5f);
	info("OmniCE REGS");
	dump_reg_range(ov, 0x70, 0x79);
	/* NOTE: Quantization tables are not readable. You will get the value
	 * in reg. 0x79 for every table register */
	dump_reg_range(ov, 0x80, 0x9f);
	dump_reg_range(ov, 0xa0, 0xbf);

}

static void ov518_dump_regs(struct usb_ov511 *ov)
{
	info("VIDEO MODE REGS");
	dump_reg_range(ov, 0x20, 0x2f);
	info("DATA PUMP AND SNAPSHOT REGS");
	dump_reg_range(ov, 0x30, 0x3f);
	info("I2C REGS");
	dump_reg_range(ov, 0x40, 0x4f);
	info("SYSTEM CONTROL AND VENDOR REGS");
	dump_reg_range(ov, 0x50, 0x5f);
	info("60 - 6F");
	dump_reg_range(ov, 0x60, 0x6f);
	info("70 - 7F");
	dump_reg_range(ov, 0x70, 0x7f);
	info("Y QUANTIZATION TABLE");
	dump_reg_range(ov, 0x80, 0x8f);
	info("UV QUANTIZATION TABLE");
	dump_reg_range(ov, 0x90, 0x9f);
	info("A0 - BF");
	dump_reg_range(ov, 0xa0, 0xbf);
	info("CBR");
	dump_reg_range(ov, 0xc0, 0xcf);
}
#endif

/*****************************************************************************/

/* Temporarily stops OV511 from functioning. Must do this before changing
 * registers while the camera is streaming */
static inline int ov51x_stop(struct usb_ov511 *ov)
{
	PDEBUG(4, "stopping");
	ov->stopped = 1;
	switch (ov->bclass) {
	case BCL_OV519:
		return (reg_w(ov, OV519_SYS_RESET1, 0x0f));
		break;
	default:
		err("ov51x_stop: invalid bridge type");
	}
	return -1;
}

/* Restarts OV511 after ov511_stop() is called. Has no effect if it is not
 * actually stopped (for performance). */
static inline int ov51x_restart(struct usb_ov511 *ov)
{
	int rc = 0;

	if (ov->stopped) {
		PDEBUG(4, "restarting");
		ov->stopped = 0;

		/* Reinitialize the stream */
		switch (ov->bclass) {
		case BCL_OV519:
			rc = reg_w(ov, OV519_SYS_RESET1, 0x00);
			break;
		default:
			err("ov51x_restart: invalid bridge type");
			rc = -EINVAL;
		}
	}

	return rc;
}

/* Sleeps until no frames are active. Returns !0 if got signal */
static int ov51x_wait_frames_inactive(struct usb_ov511 *ov)
{
	return wait_event_interruptible(ov->wq, ov->curframe < 0);
}

/* Resets the hardware snapshot button */
static void ov51x_clear_snapshot(struct usb_ov511 *ov)
{
	err("clear snap: invalid bridge type");
}

/* This does an initial reset of an OmniVision sensor and ensures that I2C
 * is synchronized. Returns <0 for failure.
 */
static int init_ov_sensor(struct usb_ov511 *ov)
{
	int i, success;

//        info("init_ov_sensor");
	/* Reset the sensor */
	if (i2c_w(ov, 0x12, 0x80) < 0)
		return -EIO;

	/* Wait for it to initialize */
	set_current_state(TASK_UNINTERRUPTIBLE);
	schedule_timeout(1 + 150 * HZ / 1000);

	for (i = 0, success = 0; i < i2c_detect_tries && !success; i++) {
		if ((i2c_r(ov, OV7610_REG_ID_HIGH) == 0x7F) &&
		    (i2c_r(ov, OV7610_REG_ID_LOW) == 0xA2)) {
//                        info("init_ov_sensor:sucess");
			success = 1;
			continue;
		}

		/* Reset the sensor */
		if (i2c_w(ov, 0x12, 0x80) < 0)
			return -EIO;
		/* Wait for it to initialize */
		set_current_state(TASK_UNINTERRUPTIBLE);
		schedule_timeout(1 + 150 * HZ / 1000);
		/* Dummy read to sync I2C */
		if (i2c_r(ov, 0x00) < 0)
			return -EIO;
	}

	if (!success)
		return -EIO;

	PDEBUG(1, "I2C synced in %d attempt(s)", i);

	return 0;
}


/* Note: Unlike the OV511/OV511+, the size argument does NOT include the
 * optional packet number byte. The actual size *is* stored in ov->packet_size,
 * though. */
static int ov519_set_packet_size(struct usb_ov511 *ov, int size)
{
	int alt;

	if (ov51x_stop(ov) < 0)
		return -EIO;


	if (size == 0)
		alt = OV519_ALT_SIZE_0;
	else if (size == 384)
		alt = OV519_ALT_SIZE_384;
	else if (size == 512)
		alt = OV519_ALT_SIZE_512;
	else if (size == 768)
		alt = OV519_ALT_SIZE_768;
	else if (size == 896)
		alt = OV519_ALT_SIZE_896;
	else {
		err("Set packet size: invalid size (%d)", size);
		return -EINVAL;
	}

	ov->packet_size = size;
	if (size > 0) {
		/* Program ISO FIFO size reg (packet number isn't included) */
		//~~~ is this nessecary?        ov518_reg_w32(ov, 0x30, size, 2);

		if (ov->packet_numbering)
			++ov->packet_size;
	}

//      printk("ov->dev=%x,ov->iface=%d, alt=%d\n",ov->dev,ov->iface, alt);

	if (usb_set_interface(ov->dev, ov->iface, alt) < 0) {
		printk("Set packet size: set interface error\n");
		return -EBUSY;
	}


	/* Initialize the stream */

	if (size > 0) {
		if (ov51x_restart(ov) < 0)
			return -EIO;
	}
//      if (ov51x_reset(ov, OV511_RESET_NOREGS) < 0)
//              return -EIO;

	return 0;
}

/* Switch on standard JPEG compression. Returns 0 for success. */
static int ov519_init_compression(struct usb_ov511 *ov)
{
	int rc = 0;

	if (!ov->compress_inited) {
		if (reg_setbit(ov, OV519_SYS_EN_CLK1, 1, 2) < 0) {
			err("Error switching to compressed mode");
			rc = -EIO;
			goto out;
		}
	}

	ov->compress_inited = 1;
      out:
	return rc;
}

/* -------------------------------------------------------------------------- */

/* Sets sensor's contrast setting to "val" */
static int sensor_set_contrast(struct usb_ov511 *ov, unsigned short val)
{
	int rc;

	PDEBUG(3, "%d", val);

	if (ov->stop_during_set)
		if (ov51x_stop(ov) < 0)
			return -EIO;

	switch (ov->sensor) {
	default:
		{
			PDEBUG(3, "Unsupported with this sensor");
			rc = -EPERM;
			goto out;
		}
	}

	rc = 0;			/* Success */
	ov->contrast = val;
      out:
	if (ov51x_restart(ov) < 0)
		return -EIO;

	return rc;
}

/* Gets sensor's contrast setting */
static int sensor_get_contrast(struct usb_ov511 *ov, unsigned short *val)
{
	switch (ov->sensor) {
	default:
		PDEBUG(3, "Unsupported with this sensor");
		return -EPERM;
	}

	PDEBUG(3, "%d", *val);
	ov->contrast = *val;

	return 0;
}

/* -------------------------------------------------------------------------- */

/* Sets sensor's brightness setting to "val" */
static int sensor_set_brightness(struct usb_ov511 *ov, unsigned short val)
{
	int rc;
	PDEBUG(4, "%d", val);

	if (ov->stop_during_set)
		if (ov51x_stop(ov) < 0)
			return -EIO;

	switch (ov->sensor) {
	default:
		PDEBUG(3, "Unsupported with this sensor");
		rc = -EPERM;
		goto out;
	}

	rc = 0;			/* Success */
	ov->brightness = val;
	
out:
	if (ov51x_restart(ov) < 0)
		return -EIO;

	return rc;
}

/* Gets sensor's brightness setting */
static int sensor_get_brightness(struct usb_ov511 *ov, unsigned short *val)
{
	switch (ov->sensor) {
	default:
		PDEBUG(3, "Unsupported with this sensor");
		return -EPERM;
	}

	PDEBUG(3, "%d", *val);
	ov->brightness = *val;

	return 0;
}

/* -------------------------------------------------------------------------- */

/* Sets sensor's saturation (color intensity) setting to "val" */
static int sensor_set_saturation(struct usb_ov511 *ov, unsigned short val)
{
	int rc;
	PDEBUG(3, "%d", val);

	if (ov->stop_during_set)
		if (ov51x_stop(ov) < 0)
			return -EIO;

	switch (ov->sensor) {
	default:
		PDEBUG(3, "Unsupported with this sensor");
		rc = -EPERM;
		goto out;
	}

	rc = 0;			/* Success */
	ov->colour = val;
      out:
	if (ov51x_restart(ov) < 0)
		return -EIO;

	return rc;
}

/* Gets sensor's saturation (color intensity) setting */
static int sensor_get_saturation(struct usb_ov511 *ov, unsigned short *val)
{

	switch (ov->sensor) {
	default:
		PDEBUG(3, "Unsupported with this sensor");
		return -EPERM;
	}

	PDEBUG(3, "%d", *val);
	ov->colour = *val;

	return 0;
}

/* -------------------------------------------------------------------------- */

/* Sets sensor's hue (red/blue balance) setting to "val" */
static int sensor_set_hue(struct usb_ov511 *ov, unsigned short val)
{
	int rc;
	PDEBUG(3, "%d", val);

	if (ov->stop_during_set)
		if (ov51x_stop(ov) < 0)
			return -EIO;

	switch (ov->sensor) {
	default:
		PDEBUG(3, "Unsupported with this sensor");
		rc = -EPERM;
		goto out;
	}

	rc = 0;			/* Success */
	ov->hue = val;
      out:
	if (ov51x_restart(ov) < 0)
		return -EIO;

	return rc;
}

/* Gets sensor's hue (red/blue balance) setting */
static int sensor_get_hue(struct usb_ov511 *ov, unsigned short *val)
{
	switch (ov->sensor) {
	default:
		PDEBUG(3, "Unsupported with this sensor");
		return -EPERM;
	}

	PDEBUG(3, "%d", *val);
	ov->hue = *val;

	return 0;
}

/* -------------------------------------------------------------------------- */

static int sensor_set_picture(struct usb_ov511 *ov, struct video_picture *p)
{
	int rc;
	PDEBUG(4, "sensor_set_picture");

	ov->whiteness = p->whiteness;

	/* Don't return error if a setting is unsupported, or rest of settings
	 * will not be performed */

	rc = sensor_set_contrast(ov, p->contrast);
	if (FATAL_ERROR(rc))
		return rc;

	rc = sensor_set_brightness(ov, p->brightness);
	if (FATAL_ERROR(rc))
		return rc;

	rc = sensor_set_saturation(ov, p->colour);
	if (FATAL_ERROR(rc))
		return rc;

	rc = sensor_set_hue(ov, p->hue);
	if (FATAL_ERROR(rc))
		return rc;

	return 0;
}

static int sensor_get_picture(struct usb_ov511 *ov, struct video_picture *p)
{
	int rc;
	PDEBUG(4, "sensor_get_picture");

	/* Don't return error if a setting is unsupported, or rest of settings
	 * will not be performed */

	rc = sensor_get_contrast(ov, &(p->contrast));
	if (FATAL_ERROR(rc))
		return rc;

	rc = sensor_get_brightness(ov, &(p->brightness));
	if (FATAL_ERROR(rc))
		return rc;

	rc = sensor_get_saturation(ov, &(p->colour));
	if (FATAL_ERROR(rc))
		return rc;

	rc = sensor_get_hue(ov, &(p->hue));
	if (FATAL_ERROR(rc))
		return rc;

	p->whiteness = 105 << 8;

	return 0;
}

/* Turns on or off the LED. Only has an effect with OV511+/OV518(+)/OV519 */
static int ov51x_led_control(struct usb_ov511 *ov, int on)
{
	int rc;
	PDEBUG(4, " (%s)", on ? "turn on" : "turn off");

	if (ov->bridge == BRG_OV519) {
		rc = reg_w_mask(ov, OV519_GPIO_IO_CTRL0, 0xee, 0xff);
		if (rc < 0)
			return rc;
		rc = reg_w_mask(ov, OV519_GPIO_DATA_OUT0, on ? 0x01 : 0x00, 0x01);
		if (rc < 0)
			return rc;
	} else 
		return -EINVAL;
	
	return 0;
}

/* Matches the sensor's internal frame rate to the lighting frequency.
 * Valid frequencies are:
 *	50 - 50Hz, for European and Asian lighting
 *	60 - 60Hz, for American lighting
 *
 * Tested with: OV7610, OV7620, OV76BE, OV6620
 * Unsupported: KS0127, KS0127B, SAA7111A
 * Returns: 0 for success
 */
static int sensor_set_light_freq(struct usb_ov511 *ov, int freq)
{
	int sixty;

	PDEBUG(4, "%d Hz", freq);

	if (freq == 60)
		sixty = 1;
	else if (freq == 50)
		sixty = 0;
	else {
		err("Invalid light freq (%d Hz)", freq);
		return -EINVAL;
	}

	switch (ov->sensor) {
	default:
		err("Sensor not supported for set_light_freq");
		return -EINVAL;
	}

	ov->lightfreq = freq;

	return 0;
}

/* If enable is true, turn on the sensor's banding filter, otherwise turn it
 * off. This filter tries to reduce the pattern of horizontal light/dark bands
 * caused by some (usually fluorescent) lighting. The light frequency must be
 * set either before or after enabling it with ov51x_set_light_freq().
 *
 * Tested with: OV7610, OV7620, OV76BE, OV6620.
 * Unsupported: KS0127, KS0127B, SAA7111A
 * Returns: 0 for success
 */
static int sensor_set_banding_filter(struct usb_ov511 *ov, int enable)
{
	int rc;

	PDEBUG(4, " (%s)", enable ? "turn on" : "turn off");

	rc = i2c_w_mask(ov, 0x2d, enable ? 0x04 : 0x00, 0x04);
	if (rc < 0)
		return rc;

	ov->bandfilt = enable;

	return 0;
}

/* If enable is true, turn on the sensor's auto brightness control, otherwise
 * turn it off.
 *
 * Unsupported: KS0127, KS0127B, SAA7111A, OV7640
 * Returns: 0 for success
 */
static int sensor_set_auto_brightness(struct usb_ov511 *ov, int enable)
{
	int rc;

	PDEBUG(4, " (%s)", enable ? "turn on" : "turn off");

	rc = i2c_w_mask(ov, 0x2d, enable ? 0x10 : 0x00, 0x10);
	if (rc < 0)
		return rc;

	ov->auto_brt = enable;

	return 0;
}

/* If enable is true, turn on the sensor's auto exposure control, otherwise
 * turn it off.
 *
 * Unsupported: KS0127, KS0127B, SAA7111A
 * Returns: 0 for success
 */
static int sensor_set_auto_exposure(struct usb_ov511 *ov, int enable)
{
	PDEBUG(4, " (%s)", enable ? "turn on" : "turn off");

	switch (ov->sensor) {
	default:
		err("Sensor not supported for set_auto_exposure");
		return -EINVAL;
	}

	ov->auto_exp = enable;

	return 0;
}

/* If enable is true, turn on the sensor's auto gain control, otherwise
 * turn it off.
 *
 * Returns: 0 for success
 */
static int sensor_set_auto_gain(struct usb_ov511 *ov, int enable)
{
	PDEBUG(4, " (%s)", enable ? "turn on" : "turn off");

	switch (ov->sensor) {
	default:
		PDEBUG(5, "Unsupported with this sensor");
		return -EPERM;
	}

	ov->auto_gain = enable;

	return 0;
}

/* Modifies the sensor's exposure algorithm to allow proper exposure of objects
 * that are illuminated from behind.
 *
 * Tested with: OV6620, OV7620
 * Unsupported: OV7610, OV7640, OV76BE, KS0127, KS0127B, SAA7111A
 * Returns: 0 for success
 */
static int sensor_set_backlight(struct usb_ov511 *ov, int enable)
{
	PDEBUG(4, " (%s)", enable ? "turn on" : "turn off");

	switch (ov->sensor) {
	default:
		err("Sensor not supported for set_backlight");
		return -EINVAL;
	}

	ov->backlight = enable;

	return 0;
}

static int sensor_set_mirror(struct usb_ov511 *ov, int enable)
{
	PDEBUG(4, " (%s)", enable ? "turn on" : "turn off");

	switch (ov->sensor) {
	default:
		err("Sensor not supported for set_mirror");
		return -EINVAL;
	}

	ov->mirror = enable;

	return 0;
}

/* Returns number of bits per pixel (regardless of where they are located;
 * planar or not), or zero for unsupported format.
 */
static inline int get_depth(int palette)
{
	switch (palette) {
	case VIDEO_PALETTE_GREY:
		return 8;
	case VIDEO_PALETTE_YUV420:
		return 12;
	case VIDEO_PALETTE_YUV420P:
		return 12;	/* Planar */
	default:
		return 0;	/* Invalid format */
	}
}

/* Bytes per frame. Used by read(). Return of 0 indicates error */
static inline long int
get_frame_length(struct usb_ov511 *ov, struct ov511_frame *frame)
{
	if (!frame) {
		return 0;
	} else {
		if (ov->bclass == BCL_OV519) {
			return (frame->bytes_recvd);
		} else {
			return ((frame->width * frame->height
				 * get_depth(frame->format)) >> 3);
		}
	}
}

static int
mode_init_ov_sensor_regs(struct usb_ov511 *ov, struct ovsensor_window *win)
{
	int qvga = win->quarter;

	/******** Mode (VGA/QVGA) and sensor specific regs ********/

	switch (ov->sensor) {
	case SEN_OV7670:	//fylood
/*
                        i2c_w(ov, 0x12, qvga?0x20:0x00 );
                        i2c_w(ov, 0x17, qvga?0x16:0x13 );
                        i2c_w(ov, 0x18, qvga?0x04:0x01 );
                        i2c_w(ov, 0x32, qvga?0x80:0xb6 );
                        i2c_w(ov, 0x19, 0x02 );
                        i2c_w(ov, 0x1a, 0x7a );
                                                                                
                        i2c_w(ov, 0x03, 0x0a );
                        i2c_w(ov, 0x0c, qvga?0x04:0x00 );
                        i2c_w(ov, 0x3e, qvga?0x19:0x00 );
//                      i2c_w(ov, 0x70, 0x3a );
//                      i2c_w(ov, 0x71, 0x35 );
//                      i2c_w(ov, 0x72, 0x11 );
                        i2c_w(ov, 0x73, qvga?0xf1:0xf0 );
                        i2c_w(ov, 0xa5, qvga?0x01:0x02 );
*/
		break;
	default:
		return -EINVAL;
	}

	/******** Palette-specific regs ********/

	if (win->format == VIDEO_PALETTE_GREY) {
			return -EINVAL;	/* No OV6630 greyscale support yet */
	}

	/******** Clock programming ********/

	if (win->clockdiv >= 0) {
		i2c_w(ov, 0x11, win->clockdiv);
	}

	/******** Special Features ********/

	return 0;
}

static int
set_ov_sensor_window(struct usb_ov511 *ov, struct ovsensor_window *win)
{
	int hwsbase, hwebase, vwsbase, vwebase, hwscale, vwscale, ret;

	/* The different sensor ICs handle setting up of window differently.
	 * IF YOU SET IT WRONG, YOU WILL GET ALL ZERO ISOC DATA FROM OV51x!!! */
//        info("set_ov_sensor_window");
	switch (ov->sensor) {
	case SEN_OV7670:
		hwsbase = 0x2f;	/* From 7620.SET (spec is wrong) */
		hwebase = 0x2f;
		vwsbase = vwebase = 0x05;
		break;
/*
        case SEN_OV7670:
                hwsbase = 0x1a;
                hwebase = 0x1a;
                vwsbase = vwebase = 0x03;
                break;
*/
	default:
		return -EINVAL;
	}

	switch (ov->sensor) {
	case SEN_OV7670:
		if (win->quarter == 0) {	/* VGA */
			hwscale = 2;
			vwscale = 1;
		} else if (win->quarter == 1) {	/* CIF */
			hwscale = 1;
			vwscale = 1;	/* The datasheet says 0; it's wrong */
		} else if (win->quarter == 2) {	/* QVGA */
			hwscale = 1;
			vwscale = 0;
		} else if (win->quarter == 3) {	/* QCIF */
			hwscale = 0;
			vwscale = 0;
		} else {	/* CIF */
			hwscale = 1;
			vwscale = 0;	/* The datasheet says 0; it's wrong */
		}
		break;
	default:		//SEN_OV7xx0
		if (win->quarter) {	/* QVGA */
			hwscale = 1;
			vwscale = 0;
		} else {	/* VGA */
			hwscale = 2;
			vwscale = 1;
		}
	}

//        info("set_ov_sensor_window:mode_init_ov_sensor_regs");
	ret = mode_init_ov_sensor_regs(ov, win);
	if (ret < 0)
		return ret;

//        info("set_ov_sensor_window:mode_init_ov_sensor_regs:end");
/*fylood      
     if (ov->sensor != SEN_OV7710) { //fylood
	i2c_w(ov, 0x17, hwsbase + (win->x >> hwscale));
	i2c_w(ov, 0x18, hwebase + ((win->x + win->width) >> hwscale));
	i2c_w(ov, 0x19, vwsbase + (win->y >> vwscale));
	i2c_w(ov, 0x1a, vwebase + ((win->y + win->height) >> vwscale));
     }
*/
#ifdef OV511_DEBUG
	if (dump_sensor)
		dump_i2c_regs(ov);
#endif

	return 0;
}

static int
ov_sensor_mode_setup(struct usb_ov511 *ov,
		     int width, int height, int mode, int sub_flag)
{
	struct ovsensor_window win;
	int half_w = ov->maxwidth / 2;
	int half_h = ov->maxheight / 2;

//        info("ov_sensor_mode_setup");
	win.format = mode;

	/* Unless subcapture is enabled, center the image window and downsample
	 * if possible to increase the field of view */
	if (sub_flag) {
		win.x = ov->subx;
		win.y = ov->suby;
		win.width = ov->subw;
		win.height = ov->subh;
		win.quarter = 0;
	} else {
		/* NOTE: OV518(+) and OV519 does downsampling on its own */
		if ((width > half_w && height > half_h)
		    || (ov->bclass == BCL_OV519)) {
			win.width = ov->maxwidth;
			win.height = ov->maxheight;
			win.quarter = 0;
		} else if (width > half_w || height > half_h) {
			err("Illegal dimensions");
			return -EINVAL;
		} else {
			win.width = half_w;
			win.height = half_h;
			win.quarter = 1;
		}

		/* Center it */
		win.x = (win.width - width) / 2;
		win.y = (win.height - height) / 2;
	}

	if (clockdiv >= 0) {
		/* Manual override */
		win.clockdiv = clockdiv;
	} else if (ov->bridge == BRG_OV519) {
		/* Clock is determined by OV519 frame rate code */
		win.clockdiv = ov->clockdiv;
	}  else {
//                info("ov_sensor_mode_setup:sensor_else");
		switch (ov->sensor) {
		default:
			err("Invalid sensor");
			return -EINVAL;
		}
	}

//      info("Setting clock divider to %d", win.clockdiv);

	return set_ov_sensor_window(ov, &win);
}


/* Sets up the OV519 with the given image parameters
 *
 * OV519 needs a completely different approach, until we can figure out what
 * the individual registers do.
 *
 * Do not put any sensor-specific code in here (including I2C I/O functions)
 */
static int
ov519_mode_init_regs(struct usb_ov511 *ov,
		     int width, int height, int mode, int sub_flag)
{
	static struct ov511_regvals regvals_mode_init_519[] = {
		{OV511_REG_BUS, 0x5d, 0x03},	/* Turn off suspend mode */
		{OV511_REG_BUS, 0x53, 0x9f},	/* was 9b in 1.65-1.08 */
		{OV511_REG_BUS, 0x54, 0x0f},	/* bit2 (jpeg enable) */
		{OV511_REG_BUS, 0xa2, 0x20},	/* a2-a5 are undocumented */
		{OV511_REG_BUS, 0xa3, 0x18},
		{OV511_REG_BUS, 0xa4, 0x04},
		{OV511_REG_BUS, 0xa5, 0x28},
		{OV511_REG_BUS, 0x37, 0x00},	/* SetUsbInit */
		{OV511_REG_BUS, 0x55, 0x02},	/* 4.096 Mhz audio clock */
		/* Enable both fields, YUV Input, disable defect comp (why?) */
		{OV511_REG_BUS, 0x22, 0x1d},
		{OV511_REG_BUS, 0x17, 0x50},	/* undocumented */
		{OV511_REG_BUS, 0x37, 0x00},	/* undocumented */
		{OV511_REG_BUS, 0x40, 0xff},	/* I2C timeout counter */
		{OV511_REG_BUS, 0x46, 0x00},	/* I2C clock prescaler */
		{OV511_REG_BUS, 0x59, 0x04},	/* new from windrv 090403 */
		{OV511_REG_BUS, 0xff, 0x00},	/* undocumented */
		/* windows reads 0x55 at this point, why? */
		{OV511_DONE_BUS, 0x0, 0x00},
	};

//      info("ov530_mode_init_regs");
//      int hi_res;

	if (sub_flag) {
		width = ov->subw;
		height = ov->subh;
	}
//      info("width:%d, height:%d, mode:%d, sub:%d",
//             width, height, mode, sub_flag);

	if ((width % 16) || (height % 8)) {
		err("Invalid size (%d, %d)", width, height);
		return -EINVAL;
	}

	if (width < ov->minwidth || height < ov->minheight) {
		err("Requested dimensions are too small %dx%d", width, height);
		return -EINVAL;
	}
//      if (width >= 800 && height >= 600) {
//              hi_res = 1;
//      } else
	if (width > ov->maxwidth || height > ov->maxheight) {
		err("Requested dimensions are too big %dx%d", width, height);
		return -EINVAL;
	}
//       else {
//              hi_res = 0;
//      }

	if (ov51x_stop(ov) < 0)
		return -EIO;

	/******** Set the mode ********/
/*
	if (write_regvals(ov, regvals_mode_init_519))
		return -EIO;
*/
/*fylood
	reg_w(ov, OV519_CAM_H_SIZE,	width>>4);
	reg_w(ov, OV519_CAM_V_SIZE,	height>>3);
	reg_w(ov, OV519_CAM_X_OFFSETL,	0x00);
	reg_w(ov, OV519_CAM_X_OFFSETH,	0x00);
	reg_w(ov, OV519_CAM_Y_OFFSETL,	0x00);
	reg_w(ov, OV519_CAM_Y_OFFSETH,	0x00);
	reg_w(ov, OV519_CAM_DIVIDER,	0x00);
	reg_w(ov, OV519_CAM_FORMAT,	0x03); //YUV422 
	reg_w(ov, 0x26,			0x00); // Undocumented
*/

	/******** Set the framerate ********/
	if (framerate > 0) {
		ov->framerate = framerate;
	}
// FIXME: These are only valid at the max resolution.
	
//      info("ov530_mode_init_regs:1");
/*fylood else {
		err("Sensor not supported for OV519!");
		return -EINVAL;
	}
*/

	if (ov51x_restart(ov) < 0)
		return -EIO;

	/* Reset it just for good measure */
	if (ov51x_reset(ov, OV511_RESET_NOREGS) < 0)
		return -EIO;

//      info("ov530_mode_init_regs:exit");

	return 0;
}

/* This is a wrapper around the OV511, OV518, and sensor specific functions */
static int
mode_init_regs(struct usb_ov511 *ov,
	       int width, int height, int mode, int sub_flag)
{
	int rc = 0;

//      info("mode_init_regs");
	if (!ov || !ov->dev)
		return -EFAULT;

	switch (ov->bclass) {
	case BCL_OV519:
//                      info("mode_init_regs:1");
		rc = ov519_mode_init_regs(ov, width, height, mode, sub_flag);
		break;
	default:
		err("mode_init_regs: Invalid bridge class");
		rc = -EINVAL;
	}

	if (FATAL_ERROR(rc))
		return rc;

//      info("mode_init_regs:sensor");
	switch (ov->sensor) {
	case SEN_OV7670:	//fylood
		rc = ov_sensor_mode_setup(ov, width, height, mode, sub_flag);
/*
        info("open:write regs");
        reg_w_mask(ov, 0x10, 0x14, 0xff );
        reg_w_mask(ov, 0x11, 0x1e, 0xff );
        reg_w_mask(ov, 0x12, 0x00, 0xff );
        reg_w_mask(ov, 0x13, 0x00, 0xff );
        reg_w_mask(ov, 0x14, 0x00, 0xff );
        reg_w_mask(ov, 0x15, 0x00, 0xff );
        reg_w_mask(ov, 0x16, 0x00, 0xff );
        reg_w_mask(ov, 0x20, 0x0c, 0xff );
        reg_w_mask(ov, 0x25, 0x01, 0xff );
        reg_w_mask(ov, 0x26, 0x00, 0xff );
                                                                                
        i2c_w_mask(ov, 0x12, 0x10, 0xff);
        i2c_w_mask(ov, 0x11, 0x81, 0xff);
        i2c_w_mask(ov, 0x18, 0x4b, 0xff);
        i2c_w_mask(ov, 0x17, 0x23, 0xff);
        i2c_w_mask(ov, 0x32, 0xbf, 0xff);
*/
		break;
	default:
		rc = -EINVAL;
	}

	if (FATAL_ERROR(rc))
		return rc;

//      info("mode_init_regs:3");
/*fylood
	rc = sensor_set_auto_brightness(ov, ov->auto_brt);
	if (FATAL_ERROR(rc))
		return rc;

	info("mode_init_regs:4");
	rc = sensor_set_auto_exposure(ov, ov->auto_exp);
	if (FATAL_ERROR(rc))
		return rc;

	info("mode_init_regs:5");
	rc = sensor_set_auto_gain(ov, ov->auto_gain);
	if (FATAL_ERROR(rc))
		return rc;

	info("mode_init_regs:6");
	rc = sensor_set_banding_filter(ov, bandingfilter);
	if (FATAL_ERROR(rc))
		return rc;

	if (ov->lightfreq) {
		rc = sensor_set_light_freq(ov, lightfreq);
		if (FATAL_ERROR(rc))
			return rc;
	}

	info("mode_init_regs:7");
	rc = sensor_set_backlight(ov, ov->backlight);
	if (FATAL_ERROR(rc))
		return rc;

	info("mode_init_regs:8");
	rc = sensor_set_mirror(ov, ov->mirror);
	if (FATAL_ERROR(rc))
		return rc;
*/
	return 0;
}

/* This sets the default image parameters. This is useful for apps that use
 * read() and do not set these.
 */
static int ov51x_set_default_params(struct usb_ov511 *ov)
{
	int i;

//      info("ov51x_set_default_params");
	/* Set default sizes in case IOCTL (VIDIOCMCAPTURE) is not used
	 * (using read() instead). */
	for (i = 0; i < OV511_NUMFRAMES; i++) {
		ov->frame[i].width = ov->maxwidth;
		ov->frame[i].height = ov->maxheight;
		ov->frame[i].bytes_read = 0;
		if (force_palette)
			ov->frame[i].format = force_palette;
		else
			ov->frame[i].format = VIDEO_PALETTE_YUV420;
		ov->frame[i].depth = get_depth(ov->frame[i].format);
	}

//      info("%dx%d, %s", ov->maxwidth, ov->maxheight,
//             symbolic(v4l1_plist, ov->frame[0].format));

	/* Initialize to max width/height, YUV420 or RGB24 (if supported) */
//      info("ov51x_set_default_params:1");
	if (mode_init_regs(ov, ov->maxwidth, ov->maxheight,
			   ov->frame[0].format, 0) < 0)
		return -EINVAL;

	return 0;
}

/**********************************************************************
 *
 * Raw data parsing
 *
 **********************************************************************/

/* Copies a 64-byte segment at pIn to an 8x8 block at pOut. The width of the
 * image at pOut is specified by w.
 */
static inline void make_8x8(unsigned char *pIn, unsigned char *pOut, int w)
{
	unsigned char *pOut1 = pOut;
	int x, y;

	for (y = 0; y < 8; y++) {
		pOut1 = pOut;
		for (x = 0; x < 8; x++) {
			*pOut1++ = *pIn++;
		}
		pOut += w;
	}
}

static inline void
ov519_move_data(struct usb_ov511 *ov, unsigned char *in, int n)
{
	int max_raw = MAX_RAW_DATA_SIZE(ov->maxwidth, ov->maxheight);
	struct ov511_frame *frame = &ov->frame[ov->curframe];
	struct timeval *ts;

	/* Don't copy the packet number byte */
//      if (ov->packet_numbering)
//              --n;
/* Header of ov519 is 16 bytes:
 * Byte     Value      Description
 *      0               0xff    magic
 *      1               0xff    magic
 *      2               0xff    magic
 *      3               0xXX    0x50 = SOF, 0x51 = EOF
 *      9               0xXX    0x01 initial frame without data, 0x00 standard frame with image
 *      14              Lo              in EOF: length of image data / 8
 *      15              Hi
 */

//        printk("ov530_move_data\n");
//        printk("%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%d\n",in[0],in[1],in[2],in[3],in[4],in[5],in[6],in[7],in[8],in[9],(int)((in[14]) + ((int)(in[15])<<8))<<3);
	// Start Of Frame
	if ((in[0] == 0xff) && (in[1] == 0xff) && (in[2] == 0xff)) {

/*
                if (printph) {
                        info("ph: %2x %2x %2x %2x %2x %2x %2x %2x %2x %2x %2x %2x %2x %2x %2x %2x",
                                in[0], in[1], in[2],  in[3],  in[4],  in[5],  in[6],  in[7],
                                in[8], in[9], in[10], in[11], in[12], in[13], in[14], in[15]);
                }
*/

		if (in[3] == 0x50) {
//                        printk("Start Of Frame,framenum:%d\n", ov->curframe);
			goto sof;
		} else if (in[3] == 0x51) {
//                        printk("End Of Frame\n");
			goto eof;
		} else {
//                        printk("middle\n");
			goto check_middle;
		}
	} else {
		goto check_middle;
	}

      eof:
	ts = (struct timeval *)(frame->data
				+ MAX_FRAME_SIZE(ov->maxwidth, ov->maxheight));
	do_gettimeofday(ts);
//      printk("eof\n");
	datacount = 0;
	//     printk("Frame end,curframe=%d, length=%d, recvd=%d\n", ov->curframe, (int)((in[14]) + ((int)(in[15])<<8))<<3, frame->bytes_recvd - (jpeginfo?2:0));
//printk("%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%d\n",in[0],in[1],in[2],in[3],in[4],in[5],in[6],in[7],in[8],in[9],(int)((in[14]) + ((int)(in[15])<<8))<<3);

//printk("frame->bytes_recvd=%d\n",frame->bytes_recvd-(jpeginfo?2:0));
	if (in[9]) {
		//               printk("initial frame\n");
		frame->scanstate = STATE_SCANNING;
		return;
	}
	// FIXME: Since we don't know the header formats yet,
	// there is no way to know what the actual image size is
	frame->rawwidth = frame->width;
	frame->rawheight = frame->height;

	/* Validate the header data */
	RESTRICT_TO_RANGE(frame->rawwidth, ov->minwidth, ov->maxwidth);
	RESTRICT_TO_RANGE(frame->rawheight, ov->minheight, ov->maxheight);

	/* Don't allow byte count to exceed buffer size */
	//RESTRICT_TO_RANGE(frame->bytes_recvd, 8, max_raw);

//      info("ov530_move_data:scanstate");
	if (frame->scanstate == STATE_LINES) {
		int nextf;
		if (((int)((in[14]) + ((int)(in[15]) << 8)) << 3) !=
		    (frame->bytes_recvd - (jpeginfo ? 2 : 0))) {
//                      printk("1\n");
			frame->scanstate = STATE_SCANNING;
			return;
		}
//      info("ov530_move_data:jpeginfox");
		if (jpeginfo) {
			frame->data[0] = in[14];
			frame->data[1] = in[15];
		}
//      printk("move data eof:frame->data[0]=%x,frame->data[1]=%x\n",frame->data[0],frame->data[1]);
		frame->grabstate = FRAME_DONE;
		wake_up_interruptible(&frame->wq);

		/* If next frame is ready or grabbing,
		 * point to it */
		nextf = (ov->curframe + 1) % OV511_NUMFRAMES;
		ov->curframe = nextf;	//2007/6/29
/*Fylood070423:
		if (ov->frame[nextf].grabstate == FRAME_READY
		    || ov->frame[nextf].grabstate == FRAME_GRABBING) {
			ov->curframe = nextf;
			ov->frame[nextf].scanstate = STATE_SCANNING;
		} else {
			ov->curframe = -1;
		}
*/
	} else {
//              printk("EOF without SOF\n"); // This happens if there was no active frame when SOF arrived
//               printk("");
	}
	return;

      sof:
//      printk("sof\n");

	// Skip SOF Header:
	in += 16;
	n -= 16;
	frame->scanstate = STATE_LINES;
//      printk("ov530_move_data:jpeginfo\n");
	if (jpeginfo) {
//      printk("ov530_move_data:jpeginfo1\n");
		frame->bytes_recvd = 2;	// Space for length bytes. Will be written at EOF
//              printk("111111111111111sof\n");
		frame->data[0] = 0;
		frame->data[1] = 0;
	} else {
//      printk("ov530_move_data:jpeginfo2\n");
		frame->bytes_recvd = 0;
	}
	frame->compressed = 1;

      check_middle:
//      printk("middle\n");

//      if(++datacount>=100){   //100*size
//      printk("DATA ERROR EXIT2222222222\n");
//      frame->grabstate =FRAME_ERROR;
//      wake_up_interruptible(&frame->wq);

//      }
	// Are we in a frame? 
	if (frame->scanstate != STATE_LINES) {
//              printk("scanstate: no SOF yet\n");
		return;
	}
	// Dump all data exactly as received. It is standard JPEG
	frame->bytes_recvd += n;
	if (frame->bytes_recvd <= max_raw) {
//              printk("ov530_move_data:memcpy\n");
		memcpy(frame->data + frame->bytes_recvd - n, in, n);
	} else {
//              PDEBUG(3, "Raw data buffer overrun!! (%d)", frame->bytes_recvd - max_raw);
	}
}

static void ov51x_isoc_irq(struct urb *urb, struct pt_regs *regs)
{
	int i;
	struct usb_ov511 *ov;
	struct ov511_sbuf *sbuf;

//  printk("irq\n");
	if (!urb->context) {
		PDEBUG(4, "no context");
		return;
	}

	sbuf = urb->context;
	ov = sbuf->ov;

	if (!ov || !ov->dev || !ov->user) {
		printk(KERN_INFO "no device, or not open\n");
		return;
	}

	if (!ov->streaming) {
		printk(KERN_ERR "hmmm... not streaming, but got interrupt\n");
		return;
	}

	if (urb->status == -ENOENT || urb->status == -ECONNRESET) {
//                printk("Fylood%d:URB unlinked\n",urb->status);
		return;
	}

	if (urb->status != -EINPROGRESS && urb->status != 0) {
		printk(KERN_ERR "ERROR: urb->status=%d: %s\n", urb->status,
		       symbolic(urb_errlist, urb->status));
	}

	/* Copy the data received into our frame buffer */
//      printk("sbuf[%d]: Moving %d packets\n", sbuf->n,
//             urb->number_of_packets);

//if (ov->curframe != -1) {
	for (i = 0; i < urb->number_of_packets; i++) {
		/* Warning: Don't call *_move_data() if no frame active! */
//              printk("curframe:%d\n", ov->curframe);

		if (ov->curframe == -1) {
			ov->curframe = 0;
		}
//2007/6/29

//                ov->curframe= semfnum;        2007/6/29
		if (ov->curframe >= 0) {
			int n = urb->iso_frame_desc[i].actual_length;
			int st = urb->iso_frame_desc[i].status;
			unsigned char *cdata;

			urb->iso_frame_desc[i].actual_length = 0;
			urb->iso_frame_desc[i].status = 0;

//                       printk("n=%d\n",n);
			cdata = urb->transfer_buffer
			    + urb->iso_frame_desc[i].offset;
			// printk("data : [%d] len=%d, status=%d\n",i, n, st);

			if (st) {
				int j;
				printk("data error: [%d] len=%d, status=%d, cur_frame=%d\n",
				       i, n, st, ov->curframe);
				for(j=0; j<OV511_NUMFRAMES;j++) {
					ov->frame[j].grabstate = FRAME_ERROR;
					if (waitqueue_active(&ov->frame[j].wq)) {
						if (j != ov->curframe)
							printk(KERN_INFO "coin\n");
						wake_up_interruptible(&ov->frame[j].wq);
					}
				}
				return;
			}

			if (!n) {
                              //printk("Zero-length packet\n");
				continue;
			}

		
			switch (ov->bclass) {
			case BCL_OV519:
//                                     printk("ready move data\n",n);
				ov519_move_data(ov, cdata, n);
				break;
			default:
				err("Unknown bridge device (%d)", ov->bridge);
			}
		} else if (waitqueue_active(&ov->wq)) {
			wake_up_interruptible(&ov->wq);
		}
	}
//}

	/* Resubmit this URB */
	urb->dev = ov->dev;
//      printk("ov51x_isoc_irq:submit\n");

	urb->interval = 1;

//if(mk==0){
//        ov51x_unlink_isoc(ov);
//      printk("irq submit urb\n");
	if ((i = usb_submit_urb(urb, GFP_ATOMIC)) != 0)
		//err("irq  usb_submit_urb() ret %d", i);
	{
		if (i == -EL2NSYNC) {
			printk(KERN_ERR "irq submit urb err\n");
			usb_submit_urb(urb, GFP_ATOMIC);
		}
	}
//      printk("ov51x_isoc_irq:submit:%d\n",i);
//}
	return;
}

/****************************************************************************
 *
 * Stream initialization and termination
 *
 ***************************************************************************/

static int ov51x_init_isoc(struct usb_ov511 *ov)
{
	struct urb *urb;
	int fx, err, n, size;

//      info("*** Initializing capture ***");

	ov->curframe = -1;

	switch (ov->bridge) {
	case BRG_OV519:
		if (cams == 1)
			size = 896;
		else if (cams == 2)
			size = 512;
		else {
			err("\"cams\" parameter too high!");
			return -1;
		}
		size = 896;
		break;
	default:
		err("invalid bridge type");
		return -1;
	}

	// FIXME: OV518+ is hardcoded to 15 FPS (alternate 5) for now
	if (ov->bridge == BRG_OV519) {
		if (packetsize == -1) {
//fylood070429                  ov519_set_packet_size(ov, size);
			ov519_set_packet_size(ov, size);
		} else {
//                      info("Forcing packet size to %d", packetsize);
//fylood070429                  ov519_set_packet_size(ov, packetsize);
			ov519_set_packet_size(ov, size);
		}
	}
	
	ov->streaming = 1;

//fylood

	for (n = 0; n < OV511_NUMSBUF; n++) {
		urb = usb_alloc_urb(FRAMES_PER_DESC, GFP_KERNEL);
		if (!urb) {
			printk("init isoc: usb_alloc_urb ret. NULL\n");
			return -ENOMEM;
		}
		ov->sbuf[n].urb = urb;
		urb->dev = ov->dev;
		urb->context = &ov->sbuf[n];
		urb->pipe = usb_rcvisocpipe(ov->dev, OV511_ENDPOINT_ADDRESS);
		urb->transfer_flags = URB_ISO_ASAP;
		urb->transfer_buffer = ov->sbuf[n].data;
		urb->complete = ov51x_isoc_irq;
		urb->number_of_packets = FRAMES_PER_DESC;
		printk("ov->packet_size:%d\n", ov->packet_size);
		urb->transfer_buffer_length = ov->packet_size * FRAMES_PER_DESC;
		urb->interval = 1;
		for (fx = 0; fx < FRAMES_PER_DESC; fx++) {
			urb->iso_frame_desc[fx].offset = ov->packet_size * fx;
			urb->iso_frame_desc[fx].length = ov->packet_size;
		}
	}
	ov->streaming = 1;

	for (n = 0; n < OV511_NUMSBUF; n++) {
		ov->sbuf[n].urb->dev = ov->dev;
		printk("iso init submit urb\n");
		err = usb_submit_urb(ov->sbuf[n].urb, GFP_KERNEL);
		if (err) {
			printk("init isoc: usb_submit_urb(%d) ret %d\n", n,
			       err);
			return err;
		}
	}

	return 0;
}

static void ov51x_unlink_isoc(struct usb_ov511 *ov)
{
	int n;

	/* Unschedule all of the iso td's */
	for (n = OV511_NUMSBUF - 1; n >= 0; n--) {
		if (ov->sbuf[n].urb) {
			usb_unlink_urb(ov->sbuf[n].urb);
			usb_free_urb(ov->sbuf[n].urb);
			ov->sbuf[n].urb = NULL;
		}
	}
}

static void ov51x_stop_isoc(struct usb_ov511 *ov)
{
	if (!ov->streaming || !ov->dev)
		return;

//      printk("*** Stopping capture ***");

	switch (ov->bclass) {
	case BCL_OV519:
		ov519_set_packet_size(ov, 0);
		break;
	}
	ov->streaming = 0;
	ov51x_unlink_isoc(ov);
}

static int ov51x_new_frame(struct usb_ov511 *ov, int framenum)
{
	struct ov511_frame *frame;
	int newnum;

//      info("ov->curframe = %d, framenum = %d", ov->curframe, framenum);

	if (!ov->dev)
		return -1;

	/* If we're not grabbing a frame right now and the other frame is */
	/* ready to be grabbed into, then use it instead */
	if (ov->curframe == -1) {
		newnum = (framenum - 1 + OV511_NUMFRAMES) % OV511_NUMFRAMES;
		if (ov->frame[newnum].grabstate == FRAME_READY)
			framenum = newnum;
	} else
		return 0;

	frame = &ov->frame[framenum];

//      info("framenum = %d, width = %d, height = %d", framenum,
//             frame->width, frame->height);

	frame->grabstate = FRAME_GRABBING;
	frame->scanstate = STATE_SCANNING;
	frame->snapshot = 0;

	ov->curframe = framenum;

	/* Make sure it's not too big */
	if (frame->width > ov->maxwidth)
		frame->width = ov->maxwidth;

	frame->width &= ~7L;	/* Multiple of 8 */

	if (frame->height > ov->maxheight)
		frame->height = ov->maxheight;

	frame->height &= ~3L;	/* Multiple of 4 */

	return 0;
}

/****************************************************************************
 *
 * Buffer management
 *
 ***************************************************************************/

/*
 * - You must acquire buf_lock before entering this function.
 * - Because this code will free any non-null pointer, you must be sure to null
 *   them if you explicitly free them somewhere else!
 */
static void ov51x_do_dealloc(struct usb_ov511 *ov)
{
	int i;
	PDEBUG(4, "entered");

	if (ov->fbuf) {
		rvfree(ov->fbuf, OV511_NUMFRAMES
		       * MAX_DATA_SIZE(ov->maxwidth, ov->maxheight));
		ov->fbuf = NULL;
	}

	if (ov->rawfbuf) {
		vfree(ov->rawfbuf);
		ov->rawfbuf = NULL;
	}

	if (ov->tempfbuf) {
		vfree(ov->tempfbuf);
		ov->tempfbuf = NULL;
	}

	for (i = 0; i < OV511_NUMSBUF; i++) {
		if (ov->sbuf[i].data) {
			kfree(ov->sbuf[i].data);
			ov->sbuf[i].data = NULL;
		}
	}

	for (i = 0; i < OV511_NUMFRAMES; i++) {
		ov->frame[i].data = NULL;
		ov->frame[i].rawdata = NULL;
		ov->frame[i].tempdata = NULL;
		if (ov->frame[i].compbuf) {
			free_page((unsigned long)ov->frame[i].compbuf);
			ov->frame[i].compbuf = NULL;
		}
	}

	PDEBUG(4, "buffer memory deallocated");
	ov->buf_state = BUF_NOT_ALLOCATED;
	PDEBUG(4, "leaving");
}

static int ov51x_alloc(struct usb_ov511 *ov)
{
	int i;
	const int w = ov->maxwidth;
	const int h = ov->maxheight;
	const int data_bufsize = OV511_NUMFRAMES * MAX_DATA_SIZE(w, h);
	const int raw_bufsize = OV511_NUMFRAMES * MAX_RAW_DATA_SIZE(w, h);

	PDEBUG(4, "entered");
	down(&ov->buf_lock);

	if (ov->buf_state == BUF_ALLOCATED)
		goto out;

	ov->fbuf = rvmalloc(data_bufsize);
	if (!ov->fbuf)
		goto error;

	ov->rawfbuf = vmalloc(raw_bufsize);
	if (!ov->rawfbuf)
		goto error;

	memset(ov->rawfbuf, 0, raw_bufsize);

	ov->tempfbuf = vmalloc(raw_bufsize);
	if (!ov->tempfbuf)
		goto error;

	memset(ov->tempfbuf, 0, raw_bufsize);

	for (i = 0; i < OV511_NUMSBUF; i++) {
		ov->sbuf[i].data = kmalloc(FRAMES_PER_DESC *
					   MAX_FRAME_SIZE_PER_DESC, GFP_KERNEL);
		if (!ov->sbuf[i].data)
			goto error;

		PDEBUG(4, "sbuf[%d] @ %p", i, ov->sbuf[i].data);
	}

	for (i = 0; i < OV511_NUMFRAMES; i++) {
		ov->frame[i].data = ov->fbuf + i * MAX_DATA_SIZE(w, h);
		ov->frame[i].rawdata = ov->rawfbuf
		    + i * MAX_RAW_DATA_SIZE(w, h);
		ov->frame[i].tempdata = ov->tempfbuf
		    + i * MAX_RAW_DATA_SIZE(w, h);

		ov->frame[i].compbuf =
		    (unsigned char *)__get_free_page(GFP_KERNEL);
		if (!ov->frame[i].compbuf)
			goto error;

		PDEBUG(4, "frame[%d] @ %p", i, ov->frame[i].data);
	}

	ov->buf_state = BUF_ALLOCATED;
      out:
	up(&ov->buf_lock);
	PDEBUG(4, "leaving");
	return 0;
      error:
	ov51x_do_dealloc(ov);
	up(&ov->buf_lock);
	PDEBUG(4, "errored");
	return -ENOMEM;
}

static void ov51x_dealloc(struct usb_ov511 *ov)
{
	PDEBUG(4, "entered");
	down(&ov->buf_lock);
	ov51x_do_dealloc(ov);
	up(&ov->buf_lock);
	PDEBUG(4, "leaving");
}

/****************************************************************************
 *
 * V4L 1 API
 *
 ***************************************************************************/


static int ov51x_v4l1_open(struct inode *inode, struct file *file)
{
	struct video_device *vdev = video_devdata(file);
	struct usb_ov511 *ov = video_get_drvdata(vdev);
	int err, i;

/* 2.2.x needs explicit module-locking */

	printk(KERN_NOTICE "open\n");

	down(&ov->lock);

	err = -EBUSY;
	if (ov->user)
		goto out;

	ov->sub_flag = 0;

	/* In case app doesn't set them... */
/*fylood del
	err = ov51x_set_default_params(ov);
	if (err < 0)
		goto out;
*/

	/* Make sure frames are reset */
	for (i = 0; i < OV511_NUMFRAMES; i++) {
		ov->frame[i].grabstate = FRAME_UNUSED;
		ov->frame[i].bytes_read = 0;
	}

	err = ov51x_alloc(ov);
	if (err < 0)
		goto out;
	err = ov51x_init_isoc(ov);
	if (err) {
		ov51x_dealloc(ov);
		goto out;
	}

	ov->user++;
	file->private_data = vdev;
	
	if (ov->led_policy)
		ov51x_led_control(ov, 1);	//led on

	printk(KERN_NOTICE "open finish\n");

out:
	up(&ov->lock);

	return err;
}

static int ov51x_v4l1_close(struct inode *inode, struct file *file)
{
	struct video_device *vdev = file->private_data;
	struct usb_ov511 *ov = video_get_drvdata(vdev);

	printk(KERN_NOTICE "ov511_close\n");

	down(&ov->lock);

	ov->user--;
	ov51x_stop_isoc(ov);

	if (ov->led_policy)
		ov51x_led_control(ov, 0);	//led off

	if (ov->dev)
		ov51x_dealloc(ov);

	up(&ov->lock);

	/* Device unplugged while open. Only a minimum of unregistration is done
	 * here; the disconnect callback already did the rest. */
	if (!ov->dev) {
		down(&ov->cbuf_lock);
		kfree(ov->cbuf);
		ov->cbuf = NULL;
		up(&ov->cbuf_lock);

		ov51x_dealloc(ov);
		kfree(ov);
		ov = NULL;
	}

	file->private_data = NULL;
	return 0;
}

/* Do not call this function directly! */
static int
ov51x_v4l1_ioctl_internal(struct inode *inode, struct file *file,
			  unsigned int cmd, void *arg)
{
	struct video_device *vdev = file->private_data;
	struct usb_ov511 *ov = video_get_drvdata(vdev);
	int rc;

	PDEBUG(5, "IOCtl: 0x%X", cmd);

	printk(KERN_DEBUG "ov51x_v4l1_ioctl_internal\n");
	if (!ov->dev) {
		info("ov51x_v4l1_ioctl_internal:errdev");
		return -EIO;
	}

	switch (cmd) {
	case Set_VGA:
		{
			return init_sensor_vga_7670(ov);
		}
	case Set_QVGA:
		{
			return init_sensor_qvga_7670(ov);
		}
	case Set_QQVGA:
		{
			return -EINVAL;
		}
	case Set_CIF:
		{
			
			return -EINVAL;
		}
	case Set_QCIF:
		{
			return init_sensor_176x144_7670(ov);
		}
	case Set_SENSER_BF:
		{
			struct ovsensor_bf *bf = arg;
			if (ov->sensor == SEN_OV7670) {
				if (bf->autotest == 1) {
					printk("Auto detect the hz value\n");
					rc = i2c_w_mask(ov, 0x3b, 0x1a, 0xff);
				} else if (bf->autotest == 0) {
					//      i2c_w_mask(ov, 0x3b, 0x06, 0xff);       
					if (bf->hz == 50) {
						printk("hz is 50,bf->gain=%x\n", bf->gain);
						rc = i2c_w_mask(ov, 0x3b, 0x0a, 0xff);
						if (rc < 0)
							return rc;
						rc = i2c_w_mask(ov, 0x9d, bf->gain, 0xff);
					} else if (bf->hz == 60) {
						printk("hz is 60,bf->gain=%x\n", bf->gain);
						rc = i2c_w_mask(ov, 0x3b, 0x06, 0xff);
						if (rc < 0)
							return rc;
						rc = i2c_w_mask(ov, 0x9e, bf->gain, 0xff);
					}
				}
//      dump_i2c_regs(ov);
			}
			return rc;
		}
	case Set_Led:
	{
		unsigned int led = *((unsigned int *)arg);
		if (ov->led_policy) {
			return -EINVAL;
		} else {
			return ov51x_led_control(ov, led);
		}	
	}
	case VIDIOCGCAP:
		{
			struct video_capability *b = arg;

			PDEBUG(4, "VIDIOCGCAP");

//                info("ov51x_v4l1_ioctl_internal:VIDIOCGCAP");
			memset(b, 0, sizeof(struct video_capability));
			sprintf(b->name, "%s USB Camera",
				symbolic(brglist, ov->bridge));
			b->type = VID_TYPE_CAPTURE | VID_TYPE_SUBCAPTURE;
			b->channels = ov->num_inputs;
			b->audios = 0;
			b->maxwidth = ov->maxwidth;
			b->maxheight = ov->maxheight;
			b->minwidth = ov->minwidth;
			b->minheight = ov->minheight;

			return 0;
		}
	case VIDIOCGCHAN:
		{
			return -EINVAL;
		}
	case VIDIOCSCHAN:
		{
			return -EINVAL;
		}
	case VIDIOCGPICT:
		{
			struct video_picture *p = arg;

			PDEBUG(4, "VIDIOCGPICT");
//                info("ov51x_v4l1_ioctl_internal:VIDIOCGPICT");

			memset(p, 0, sizeof(struct video_picture));
			if (sensor_get_picture(ov, p))
				return -EIO;

			/* Can we get these from frame[0]? -claudio? */
			p->depth = ov->frame[0].depth;
			p->palette = ov->frame[0].format;

			return 0;
		}
	case VIDIOCSPICT:
		{
			struct video_picture *p = arg;
			int i, rc;

			PDEBUG(4, "VIDIOCSPICT");
			info("ov51x_v4l1_ioctl_internal:VIDIOCSPICT");

			if (!get_depth(p->palette))
				return -EINVAL;

			if (sensor_set_picture(ov, p))
				return -EIO;

			if (force_palette && p->palette != force_palette) {
				info("Palette rejected (%s)",
				     symbolic(v4l1_plist, p->palette));
				return -EINVAL;
			}
			// FIXME: Format should be independent of frames
			if (p->palette != ov->frame[0].format) {
				PDEBUG(4, "Detected format change");

				rc = ov51x_wait_frames_inactive(ov);
				if (rc)
					return rc;

				mode_init_regs(ov, ov->frame[0].width,
					       ov->frame[0].height, p->palette,
					       ov->sub_flag);
			}

			PDEBUG(4, "Setting depth=%d, palette=%s",
			       p->depth, symbolic(v4l1_plist, p->palette));

			for (i = 0; i < OV511_NUMFRAMES; i++) {
				ov->frame[i].depth = p->depth;
				ov->frame[i].format = p->palette;
			}

			return 0;
		}
	case VIDIOCGCAPTURE:
		{
			int *vf = arg;

			PDEBUG(4, "VIDIOCGCAPTURE");
			info("ov51x_v4l1_ioctl_internal:VIDIOCGCAPTURE");

			ov->sub_flag = *vf;
			return 0;
		}
	case VIDIOCSCAPTURE:
		{
			struct video_capture *vc = arg;

			PDEBUG(4, "VIDIOCSCAPTURE");
			info("ov51x_v4l1_ioctl_internal:VIDIOCSCAPTURE");

			if (vc->flags)
				return -EINVAL;
			if (vc->decimation)
				return -EINVAL;

			vc->x &= ~3L;
			vc->y &= ~1L;
			vc->y &= ~31L;

			if (vc->width == 0)
				vc->width = 32;

			vc->height /= 16;
			vc->height *= 16;
			if (vc->height == 0)
				vc->height = 16;

			ov->subx = vc->x;
			ov->suby = vc->y;
			ov->subw = vc->width;
			ov->subh = vc->height;

			return 0;
		}
	case VIDIOCSWIN:
		{
			struct video_window *vw = arg;
			int i, rc;

			PDEBUG(4, "VIDIOCSWIN: %dx%d", vw->width, vw->height);
			info("ov51x_v4l1_ioctl_internal:VIDIOCSWIN");

			rc = ov51x_wait_frames_inactive(ov);
			if (rc)
				return rc;

			rc = mode_init_regs(ov, vw->width, vw->height,
					    ov->frame[0].format, ov->sub_flag);
			if (rc < 0)
				return rc;

			for (i = 0; i < OV511_NUMFRAMES; i++) {
				ov->frame[i].width = vw->width;
				ov->frame[i].height = vw->height;
			}

			return 0;
		}
	case VIDIOCGWIN:
		{
			struct video_window *vw = arg;

			info("ov51x_v4l1_ioctl_internal:VIDIOCGWIN");
			memset(vw, 0, sizeof(struct video_window));
			vw->x = 0;	/* FIXME */
			vw->y = 0;
			vw->width = ov->frame[0].width;
			vw->height = ov->frame[0].height;
			vw->flags = 30;

			PDEBUG(4, "VIDIOCGWIN: %dx%d", vw->width, vw->height);

			return 0;
		}
	case VIDIOCGMBUF:
		{
			struct video_mbuf *vm = arg;
			int i;

			PDEBUG(4, "VIDIOCGMBUF");
			info("ov51x_v4l1_ioctl_internal:VIDIOCGMBUF");

			memset(vm, 0, sizeof(struct video_mbuf));
			vm->size = OV511_NUMFRAMES
			    * MAX_DATA_SIZE(ov->maxwidth, ov->maxheight);
			vm->frames = OV511_NUMFRAMES;

			vm->offsets[0] = 0;
			for (i = 1; i < OV511_NUMFRAMES; i++) {
				vm->offsets[i] = vm->offsets[i - 1]
				    + MAX_DATA_SIZE(ov->maxwidth,
						    ov->maxheight);
			}

			return 0;
		}
	case VIDIOCMCAPTURE:
		{
			struct video_mmap *vm = arg;
			unsigned int f = vm->frame;

			//info("VIDIOCMCAPTURE: frame: %d, %dx%d, %s", f, vm->width, vm->height, symbolic(v4l1_plist, vm->format));
//                printk("VIDIOCMCAPTURE\n");
			// Mark it as ready
//                ov->frame[f].grabstate = FRAME_READY;
			ov->frame[f].grabstate = FRAME_GRABBING;

			return ov51x_new_frame(ov, f);
		}
	case VIDIOCSYNC:
		{
			unsigned int fnum = *((unsigned int *)arg);
			struct ov511_frame *frame;
			int rc;
			int fx, err, n;
			int i, frmx = -1;

//                printk("VIDIOCSYNC\n");

			//////////////////////
			semfnum = fnum;

/*                ov51x_unlink_isoc(ov);
                for (n = 0; n < OV511_NUMSBUF; n++) {
                   ov->sbuf[n].urb = usb_alloc_urb(FRAMES_PER_DESC, GFP_KERNEL);
                   if (!ov->sbuf[n].urb) {
                           printk("ov51x_v4l1_read: usb_alloc_urb NULL\n");
                           return -ENOMEM;
                   }
                   ov->sbuf[n].urb->dev = ov->dev;
                   ov->sbuf[n].urb->context = &ov->sbuf[n];
                   ov->sbuf[n].urb->pipe = usb_rcvisocpipe(ov->dev, OV511_ENDPOINT_ADDRESS);
                   ov->sbuf[n].urb->transfer_flags = URB_ISO_ASAP;
                   ov->sbuf[n].urb->transfer_buffer = ov->sbuf[n].data;
                   ov->sbuf[n].urb->complete = ov51x_isoc_irq;
                   ov->sbuf[n].urb->number_of_packets = FRAMES_PER_DESC;
//                   printk("ioctl:ov->packet_size %d\n",ov->packet_size);
                   ov->sbuf[n].urb->transfer_buffer_length = ov->packet_size * FRAMES_PER_DESC;
                   ov->sbuf[n].urb->interval = 1;  //fylood
                   for (fx = 0; fx < FRAMES_PER_DESC; fx++) {
                           ov->sbuf[n].urb->iso_frame_desc[fx].offset = ov->packet_size * fx;
                           ov->sbuf[n].urb->iso_frame_desc[fx].length = ov->packet_size;
                   }
                } //for(n=0;) end
//            printk("ioctl:submit\n");
                for (n = 0; n < OV511_NUMSBUF; n++) {
                   ov->sbuf[n].urb->dev = ov->dev;
//			printk("VIDIOCSYNC submit urb\n");

                   err = usb_submit_urb(ov->sbuf[n].urb, GFP_KERNEL);
//                  printk("ioctl: usb_submit_urb(%d)ok%d\n", n, err);
                   if (err) {
                           printk("ioctl: usb_submit_urb(%d) ret %d\n", n, err);
                           return err;
                   }
                } //for(n=0;) end
                

                // See if a frame is completed, then use it.
                if (ov->frame[0].grabstate >= FRAME_DONE) {
                   ov->frame[0].grabstate >= FRAME_GRABBING;
                   frmx = 0;
                }
                else if (ov->frame[1].grabstate >= FRAME_DONE) {
                   ov->frame[1].grabstate >= FRAME_GRABBING;
                   frmx = 1;
                }
                                                                                
                if (frmx == -1) {
//                   printk("ioctl: frmx=-1\n");
                   if (ov->frame[0].grabstate == FRAME_GRABBING)
                           frmx = 0;
                   else if (ov->frame[1].grabstate == FRAME_GRABBING)
                           frmx = 1;
                }
                                                                                
                if (frmx == -1) {
//                   printk("ioctl: frmx\n");
                   if ((rc = ov51x_new_frame(ov, frmx = 0))) {
                          printk("read: ov51x_new_frame error\n");
                   }
                }
*/
			frame = &ov->frame[fnum];
			//////////////////////
//                printk("syncing to frame %d, grabstate = %d\n", fnum, frame->grabstate);
//                printk("%d,%d,%d,%d,%d\n", FRAME_UNUSED,FRAME_READY,FRAME_GRABBING,FRAME_ERROR,FRAME_DONE);

			if (!ov->dev)
				return -EIO;

//                printk("waiting...\n");

//                        printk("sync\n");
			rc = wait_event_interruptible(frame->wq,
						      (frame->grabstate ==
						       FRAME_DONE)
						      || (frame->grabstate ==
							  FRAME_ERROR));

//                       printk("sync:%d\n",rc);
			if (rc)
				return rc;
//if(frame->data[0]==0&&frame->data[1]==0)
//      printk("driver:frame->data = 0\n");
			if (frame->grabstate == FRAME_ERROR)
				memcpy(frame->data, "STOP", 4);

//                printk("waiting end...\n");

			return 0;
		}
	case VIDIOCGFBUF:
		{
			struct video_buffer *vb = arg;

			PDEBUG(4, "VIDIOCGFBUF");
			info("ov51x_v4l1_ioctl_internal:VIDIOCGFBUF");

			memset(vb, 0, sizeof(struct video_buffer));

			return 0;
		}
	case VIDIOCGUNIT:
		{
			struct video_unit *vu = arg;

			PDEBUG(4, "VIDIOCGUNIT");
			info("ov51x_v4l1_ioctl_internal:VIDIOCGUNIT");

			memset(vu, 0, sizeof(struct video_unit));

			vu->video = ov->vdev->minor;
			vu->vbi = VIDEO_NO_UNIT;
			vu->radio = VIDEO_NO_UNIT;
			vu->audio = VIDEO_NO_UNIT;
			vu->teletext = VIDEO_NO_UNIT;

			return 0;
		}
	case OV511IOC_WI2C:
		{
			struct ov511_i2c_struct *w = arg;

			info("ov51x_v4l1_ioctl_internal:OV511IOC_WI2C");
			return i2c_w_slave(ov, w->slave, w->reg, w->value,
					   w->mask);
		}
	case OV511IOC_RI2C:
		{
			struct ov511_i2c_struct *r = arg;
			int rc;

			info("ov51x_v4l1_ioctl_internal:OV511IOC_RI2C");
			rc = i2c_r_slave(ov, r->slave, r->reg);
			if (rc < 0)
				return rc;

			r->value = rc;
			return 0;
		}
	default:
		PDEBUG(3, "Unsupported IOCtl: 0x%X", cmd);
		return -ENOIOCTLCMD;
	}			/* end switch */

	return 0;
}

static int
ov51x_v4l1_ioctl(struct inode *inode, struct file *file,
		 unsigned int cmd, unsigned long arg)
{
	struct video_device *vdev = file->private_data;
	struct usb_ov511 *ov = video_get_drvdata(vdev);
	int rc;

	if (down_interruptible(&ov->lock))
		return -EINTR;

	rc = video_usercopy(inode, file, cmd, arg, ov51x_v4l1_ioctl_internal);

	up(&ov->lock);
	return rc;
}

static int
 ov51x_v4l1_mmap(struct file *file, struct vm_area_struct *vma)
{
	struct video_device *vdev = file->private_data;
	unsigned long start = vma->vm_start;
	unsigned long size = vma->vm_end - vma->vm_start;
	struct usb_ov511 *ov = video_get_drvdata(vdev);
	unsigned long page, pos;

	if (ov->dev == NULL)
		return -EIO;
	
	if (size > (((OV511_NUMFRAMES
		      * MAX_DATA_SIZE(ov->maxwidth, ov->maxheight)
		      + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1))))
		return -EINVAL;

	if (down_interruptible(&ov->lock))
		return -EINTR;

	pos = (unsigned long)ov->fbuf;
	while (size > 0) {
		page = kvirt_to_pa(pos);
		if (remap_pfn_range(vma, start, page >> PAGE_SHIFT, PAGE_SIZE,
				    PAGE_SHARED)) {
			up(&ov->lock);
			return -EAGAIN;
		}
		start += PAGE_SIZE;
		pos += PAGE_SIZE;
		if (size > PAGE_SIZE)
			size -= PAGE_SIZE;
		else
			size = 0;
	}

	up(&ov->lock);
	return 0;
}


static struct file_operations ov511_fops = {
	.owner = THIS_MODULE,
	.open = ov51x_v4l1_open,
	.release = ov51x_v4l1_close,
	.mmap = ov51x_v4l1_mmap,
	.ioctl = ov51x_v4l1_ioctl,
	.llseek = no_llseek,
};

static struct video_device vdev_template = {
	.owner = THIS_MODULE,
	.name = "OV51x USB Camera",
	.type = VID_TYPE_CAPTURE,
	.hardware = VID_HARDWARE_OV511,
	.fops = &ov511_fops,
	.release = video_device_release,
	.minor = -1,
};


/****************************************************************************
 *
 * OV511 and sensor configuration
 *
 ***************************************************************************/


/* This initializes the OV7610, OV7620, or OV76BE sensor. The OV76BE uses
 * the same register settings as the OV7610, since they are very similar.
 */
static int ov7xx0_configure(struct usb_ov511 *ov)
{
	int rc, high, low;

	static struct ov511_regvals regvals_norm_7670[] = {
		{OV511_I2C_BUS, 0x11, 0x03},
		{OV511_I2C_BUS, 0x3a, 0x04},
		{OV511_I2C_BUS, 0x12, 0x00},
		{OV511_I2C_BUS, 0x17, 0x13},
		{OV511_I2C_BUS, 0x18, 0x01},
		{OV511_I2C_BUS, 0x32, 0xb6},
		{OV511_I2C_BUS, 0x19, 0x02},
		{OV511_I2C_BUS, 0x1a, 0x7a},
		{OV511_I2C_BUS, 0x03, 0x0a},
		{OV511_I2C_BUS, 0x0c, 0x00},
		{OV511_I2C_BUS, 0x3e, 0x00},
		{OV511_I2C_BUS, 0x70, 0x3a},
		{OV511_I2C_BUS, 0x71, 0x35},
		{OV511_I2C_BUS, 0x72, 0x11},
		{OV511_I2C_BUS, 0x73, 0xf0},
		{OV511_I2C_BUS, 0xa2, 0x02},
		{OV511_I2C_BUS, 0x7a, 0x20},
		{OV511_I2C_BUS, 0x7b, 0x1c},
		{OV511_I2C_BUS, 0x7c, 0x28},
		{OV511_I2C_BUS, 0x7d, 0x3c},
		{OV511_I2C_BUS, 0x7e, 0x5a},
		{OV511_I2C_BUS, 0x7f, 0x68},
		{OV511_I2C_BUS, 0x80, 0x76},
		{OV511_I2C_BUS, 0x81, 0x80},
		{OV511_I2C_BUS, 0x82, 0x88},
		{OV511_I2C_BUS, 0x83, 0x8f},
		{OV511_I2C_BUS, 0x84, 0x96},
		{OV511_I2C_BUS, 0x85, 0xa3},
		{OV511_I2C_BUS, 0x86, 0xaf},
		{OV511_I2C_BUS, 0x87, 0xc4},
		{OV511_I2C_BUS, 0x88, 0xd7},
		{OV511_I2C_BUS, 0x89, 0xe8},
		{OV511_I2C_BUS, 0x13, 0xe0},
		{OV511_I2C_BUS, 0x00, 0x00},
		{OV511_I2C_BUS, 0x10, 0x00},
		{OV511_I2C_BUS, 0x0d, 0x40},
		{OV511_I2C_BUS, 0x14, 0x38},
		{OV511_I2C_BUS, 0xa5, 0x05},
		{OV511_I2C_BUS, 0xab, 0x07},
		{OV511_I2C_BUS, 0x24, 0x95},
		{OV511_I2C_BUS, 0x25, 0x33},
		{OV511_I2C_BUS, 0x26, 0xe3},
		{OV511_I2C_BUS, 0x9f, 0x78},
		{OV511_I2C_BUS, 0xa0, 0x68},
		{OV511_I2C_BUS, 0xa1, 0x0b},
		{OV511_I2C_BUS, 0xa6, 0xd8},
		{OV511_I2C_BUS, 0xa7, 0xd8},
		{OV511_I2C_BUS, 0xa8, 0xf0},
		{OV511_I2C_BUS, 0xa9, 0x90},
		{OV511_I2C_BUS, 0xaa, 0x94},
		{OV511_I2C_BUS, 0x13, 0xe5},

		{OV511_I2C_BUS, 0x0e, 0x61},
		{OV511_I2C_BUS, 0x0f, 0x4b},
		{OV511_I2C_BUS, 0x16, 0x02},
		{OV511_I2C_BUS, 0x21, 0x02},
		{OV511_I2C_BUS, 0x22, 0x91},
		{OV511_I2C_BUS, 0x29, 0x07},
		{OV511_I2C_BUS, 0x33, 0x03},
		{OV511_I2C_BUS, 0x35, 0x0b},
		{OV511_I2C_BUS, 0x37, 0x1c},
		{OV511_I2C_BUS, 0x38, 0x71},
		{OV511_I2C_BUS, 0x3c, 0x78},
		{OV511_I2C_BUS, 0x4d, 0x40},
		{OV511_I2C_BUS, 0x4e, 0x20},
		{OV511_I2C_BUS, 0x69, 0x55},
		{OV511_I2C_BUS, 0x6b, 0x4a},
		{OV511_I2C_BUS, 0x74, 0x19},
		{OV511_I2C_BUS, 0x8d, 0x4f},
		{OV511_I2C_BUS, 0x8e, 0x00},
		{OV511_I2C_BUS, 0x8f, 0x00},
		{OV511_I2C_BUS, 0x90, 0x00},
		{OV511_I2C_BUS, 0x91, 0x00},
		{OV511_I2C_BUS, 0x96, 0x00},
		{OV511_I2C_BUS, 0x9a, 0x80},
		{OV511_I2C_BUS, 0xb0, 0x8c},
		{OV511_I2C_BUS, 0xb1, 0x0c},
		{OV511_I2C_BUS, 0xb2, 0x0e},
		{OV511_I2C_BUS, 0xb3, 0x82},
		{OV511_I2C_BUS, 0xb8, 0x0a},

		{OV511_I2C_BUS, 0x43, 0x14},
		{OV511_I2C_BUS, 0x44, 0xf0},
		{OV511_I2C_BUS, 0x45, 0x34},
		{OV511_I2C_BUS, 0x46, 0x58},
		{OV511_I2C_BUS, 0x47, 0x28},
		{OV511_I2C_BUS, 0x48, 0x3a},
		{OV511_I2C_BUS, 0x59, 0x88},
		{OV511_I2C_BUS, 0x5a, 0x88},
		{OV511_I2C_BUS, 0x5b, 0x44},
		{OV511_I2C_BUS, 0x5c, 0x67},
		{OV511_I2C_BUS, 0x5d, 0x49},
		{OV511_I2C_BUS, 0x5e, 0x0e},
		{OV511_I2C_BUS, 0x6c, 0x0a},
		{OV511_I2C_BUS, 0x6d, 0x55},
		{OV511_I2C_BUS, 0x6e, 0x11},
		{OV511_I2C_BUS, 0x6f, 0x9f},	//9e, 0xfor, 0xadvance, 0xAWB
		{OV511_I2C_BUS, 0x6a, 0x40},
		{OV511_I2C_BUS, 0x01, 0x40},
		{OV511_I2C_BUS, 0x02, 0x40},
		{OV511_I2C_BUS, 0x13, 0xe7},

		{OV511_I2C_BUS, 0x4f, 0x80},
		{OV511_I2C_BUS, 0x50, 0x80},
		{OV511_I2C_BUS, 0x51, 0x00},
		{OV511_I2C_BUS, 0x52, 0x22},
		{OV511_I2C_BUS, 0x53, 0x5e},
		{OV511_I2C_BUS, 0x54, 0x80},
		{OV511_I2C_BUS, 0x58, 0x9e},

		{OV511_I2C_BUS, 0x41, 0x08},
		{OV511_I2C_BUS, 0x3f, 0x00},
		{OV511_I2C_BUS, 0x75, 0x05},
		{OV511_I2C_BUS, 0x76, 0x61},
		{OV511_I2C_BUS, 0x4c, 0x00},
		{OV511_I2C_BUS, 0x77, 0x01},
		{OV511_I2C_BUS, 0x3d, 0xc2},
		{OV511_I2C_BUS, 0x4b, 0x09},
		{OV511_I2C_BUS, 0xc9, 0x60},
		{OV511_I2C_BUS, 0x41, 0x38},
		{OV511_I2C_BUS, 0x56, 0x40},
		{OV511_I2C_BUS, 0x34, 0x11},
		{OV511_I2C_BUS, 0x3b, 0xc2},	// 02: No AutoFrameDrop
		{OV511_I2C_BUS, 0xa4, 0x88},
		{OV511_I2C_BUS, 0x96, 0x00},
		{OV511_I2C_BUS, 0x97, 0x30},
		{OV511_I2C_BUS, 0x98, 0x20},
		{OV511_I2C_BUS, 0x99, 0x20},
		{OV511_I2C_BUS, 0x9a, 0x84},
		{OV511_I2C_BUS, 0x9b, 0x29},
		{OV511_I2C_BUS, 0x9c, 0x03},
		{OV511_I2C_BUS, 0x9d, 0x4c},
		{OV511_I2C_BUS, 0x9e, 0x3f},
		{OV511_I2C_BUS, 0x78, 0x04},

		{OV511_I2C_BUS, 0x79, 0x01},
		{OV511_I2C_BUS, 0xc8, 0xf0},
		{OV511_I2C_BUS, 0x79, 0x0f},
		{OV511_I2C_BUS, 0xc8, 0x20},
		{OV511_I2C_BUS, 0x79, 0x10},
		{OV511_I2C_BUS, 0xc8, 0x7e},
		{OV511_I2C_BUS, 0x79, 0x0b},
		{OV511_I2C_BUS, 0xc8, 0x01},
		{OV511_I2C_BUS, 0x79, 0x0c},
		{OV511_I2C_BUS, 0xc8, 0x07},
		{OV511_I2C_BUS, 0x79, 0x0d},
		{OV511_I2C_BUS, 0xc8, 0x20},
		{OV511_I2C_BUS, 0x79, 0x09},
		{OV511_I2C_BUS, 0xc8, 0x80},
		{OV511_I2C_BUS, 0x79, 0x02},
		{OV511_I2C_BUS, 0xc8, 0xc0},
		{OV511_I2C_BUS, 0x79, 0x03},
		{OV511_I2C_BUS, 0xc8, 0x40},
		{OV511_I2C_BUS, 0x79, 0x05},
		{OV511_I2C_BUS, 0xc8, 0x30},
		{OV511_I2C_BUS, 0x79, 0x26},
		{OV511_DONE_BUS, 0x0, 0x00},
	};

	PDEBUG(4, "starting configuration");
//      info("ov7xx0_configure\n");

	if (init_ov_sensor(ov) < 0) {
		err("Failed to read sensor ID. You might not have an");
		err("OV76xx, or it might not be responding. Report");
		err("this to " EMAIL);
		err("This is only a warning. You can attempt to use");
		err("your camera anyway");
	} else {
		PDEBUG(1, "OV7xx0 initialized");
	}

	if ((i2c_r(ov, 0x0a) == 0x76) && (i2c_r(ov, 0x0b) == 0x73)) {	//update:1
		printk(KERN_INFO "Sensor is ov7670\n");
		ov->sensor = SEN_OV7670;
		ov51x_led_control(ov, 1);	//led on
	} else {
		err("Unknown image sensor version, go ahead anyway ...");
		ov->sensor = SEN_OV7670;
		ov51x_led_control(ov, 1);	//led on
	}			//judge sensor type end

	if (ov->sensor == SEN_OV7670) {
		info("Writing 7670 registers");
//              if (write_regvals(ov, regvals_norm_7670))
//                      return -1;
	} 
//        info("ov7xx0_configure:1");

/*fylood if (ov->sensor == SEN_OV7710) {
	ov->maxwidth = 320;
	ov->maxheight = 240;
	ov->minwidth = 320;
	ov->minheight = 240;
}else{
*/
	/* Set sensor-specific vars */
	ov->maxwidth = 640;
	ov->maxheight = 480;
	ov->minwidth = 64;
	ov->minheight = 48;
//}     
	// FIXME: These do not match the actual settings yet
	ov->brightness = 0x80 << 8;
	ov->contrast = 0x80 << 8;
	ov->colour = 0x80 << 8;
	ov->hue = 0x80 << 8;

	return 0;
}

/* This initializes the OV518/OV518+ and the sensor */
static int ov519_configure(struct usb_ov511 *ov)
{
/*fylood
	static struct ov511_regvals regvals_init_519[] = {
		{ OV511_REG_BUS, 0x5d,	0x03 },
		{ OV511_REG_BUS, 0x53,	0x9b },
		{ OV511_REG_BUS, 0x54,	0x0f },
		{ OV511_REG_BUS, 0xa2,	0x20 },
		{ OV511_REG_BUS, 0xa3,	0x18 },
		{ OV511_REG_BUS, 0xa4,	0x04 },
		{ OV511_REG_BUS, 0xa5,	0x28 },
		{ OV511_REG_BUS, 0x37,	0x00 },
		{ OV511_REG_BUS, 0x55,	0x02 },
		{ OV511_REG_BUS, 0x20,	0x0d },
		{ OV511_REG_BUS, 0x21,	0x38 },
		{ OV511_REG_BUS, 0x22,	0x1d },
		{ OV511_REG_BUS, 0x17,	0x50 },
		{ OV511_REG_BUS, 0x37,	0x00 },
		{ OV511_REG_BUS, 0x40,	0xff },
		{ OV511_REG_BUS, 0x46,	0x00 },
        }; //7710530
*/
	static struct ov511_regvals regvals_init_519[] = {
		{OV511_REG_BUS, 0x5a, 0x6d},	/* EnableSystem */
		/* windows reads 0x53 at this point */
		{OV511_REG_BUS, 0x53, 0x9b},
		{OV511_REG_BUS, 0x54, 0x0f},	// set bit2 to enable jpeg
		{OV511_REG_BUS, 0x5d, 0x03},
		{OV511_REG_BUS, 0x49, 0x01},
		{OV511_REG_BUS, 0x48, 0x00},
		{OV511_REG_BUS, 0xa2, 0x20},
		{OV511_REG_BUS, 0xa3, 0x18},
		{OV511_REG_BUS, 0xa4, 0x04},
		{OV511_REG_BUS, 0xa5, 0x28},
		{OV511_REG_BUS, 0x37, 0x00},
		{OV511_REG_BUS, 0x55, 0x02},
		{OV511_REG_BUS, 0x59, 0x04},	//frank
		{OV511_REG_BUS, 0x20, 0x0c},
		{OV511_REG_BUS, 0x21, 0x38},
		{OV511_REG_BUS, 0x22, 0x1d},
		{OV511_REG_BUS, 0x17, 0x50},
		{OV511_REG_BUS, 0x37, 0x00},
		{OV511_REG_BUS, 0x40, 0xff},
		{OV511_REG_BUS, 0x46, 0x00},
		{OV511_REG_BUS, 0xa0, 0x3f},	//frank

		/* Set LED pin to output mode. Bit 4 must be cleared or sensor
		 * detection will fail. This deserves further investigation. */
//              { OV511_REG_BUS, OV519_GPIO_IO_CTRL0,   0xee },
		/* windows reads 0x55 at this point */
		{OV511_DONE_BUS, 0x0, 0x00},
	};

/*
	static struct ov511_regvals regvals_init_519[] = {
		{ OV511_REG_BUS, 0x5a,	0x6d }, // EnableSystem 
		{ OV511_REG_BUS, 0x53,	0x9b },
		{ OV511_REG_BUS, 0x54,	0x0f }, // set bit2 to enable jpeg
		{ OV511_REG_BUS, 0x5d,	0x03 },
		{ OV511_REG_BUS, 0x49,	0x01 },
		{ OV511_REG_BUS, 0x48,	0x00 },

		// Set LED pin to output mode. Bit 4 must be cleared or sensor detection will fail. This deserves further investigation. 
		{ OV511_REG_BUS, OV519_GPIO_IO_CTRL0,	0xee },

		{ OV511_REG_BUS, 0x51,	0x0f },	// SetUsbInit 
		{ OV511_REG_BUS, 0x51,	0x00 },
		{ OV511_REG_BUS, 0x22,	0x00 },
		// windows reads 0x55 at this point
		{ OV511_DONE_BUS, 0x0, 0x00},
	};

	PDEBUG(4, "");
//	info("ov530_configure");
*/
	// Give it the default description
	ov->desc = symbolic(camlist, 0);
///////////////////////////
//7670:
/*
            reg_w_mask(ov, 0x5d, 0x03, 0xff );
            reg_w_mask(ov, 0x53, 0x9b, 0xff );
            reg_w_mask(ov, 0x54, 0x0f, 0xff );
            reg_w_mask(ov, 0xa2, 0x20, 0xff );
            reg_w_mask(ov, 0xa3, 0x18, 0xff );
            reg_w_mask(ov, 0xa4, 0x04, 0xff );
            reg_w_mask(ov, 0xa5, 0x28, 0xff );
            reg_w_mask(ov, 0x37, 0x00, 0xff );
            reg_w_mask(ov, 0x55, 0x02, 0xff );
            reg_w_mask(ov, 0x59, 0x04, 0xff );
            reg_w_mask(ov, 0x20, 0x0c, 0xff );
            reg_w_mask(ov, 0x21, 0x38, 0xff );
            reg_w_mask(ov, 0x22, 0x1d, 0xff );
            reg_w_mask(ov, 0x17, 0x50, 0xff );
            reg_w_mask(ov, 0x37, 0x00, 0xff );
            reg_w_mask(ov, 0x40, 0xff, 0xff );
            reg_w_mask(ov, 0x46, 0x00, 0xff );
            reg_w_mask(ov, 0xa0, 0x3f, 0xff );
*/
	//usb setting
	reg_w_mask(ov, 0x5a, 0x6d, 0xff);

	reg_w_mask(ov, 0x5d, 0x03, 0xff);
	reg_w_mask(ov, 0x53, 0x9b, 0xff);
	reg_w_mask(ov, 0x54, 0x0f, 0xff);
	reg_w_mask(ov, 0xa2, 0x20, 0xff);
	reg_w_mask(ov, 0xa3, 0x18, 0xff);
	reg_w_mask(ov, 0xa4, 0x04, 0xff);
	reg_w_mask(ov, 0xa5, 0x28, 0xff);
	reg_w_mask(ov, 0x37, 0x00, 0xff);
	reg_w_mask(ov, 0x55, 0x02, 0xff);
	reg_w_mask(ov, 0x20, 0x0d, 0xff);
	reg_w_mask(ov, 0x21, 0x38, 0xff);
	reg_w_mask(ov, 0x22, 0x1d, 0xff);
	reg_w_mask(ov, 0x17, 0x50, 0xff);
	reg_w_mask(ov, 0x37, 0x00, 0xff);
	reg_w_mask(ov, 0x40, 0xff, 0xff);
	reg_w_mask(ov, 0x46, 0x00, 0xff);

	reg_w_mask(ov, 0x51, 0x0f, 0xff);
	reg_w_mask(ov, 0x51, 0x00, 0xff);
//usb setting end
///////////////////////////
/*
	if (write_regvals(ov, regvals_init_519)){
        	info("ov530_configure:err1");
		goto error;
        }
*/
//      info("ov530_configure:1");

//        ov519_decomp_init();  //fylood

	if (ov519_init_compression(ov))
		goto error;
//      info("ov530_configure:2");

	ov->packet_numbering = 0;

//      info("ov530_configure:3");
	ov519_set_packet_size(ov, 0);

/*
	ov->primary_i2c_slave = 0x60;
	if (ov51x_set_slave_ids(ov, 0x60) < 0)
		goto error;
*/
	ov->primary_i2c_slave = OV7xx0_SID;
	if (ov51x_set_slave_ids(ov, OV7xx0_SID) < 0) {
		info("Fylood070323:err");
		goto error;
	}

	/* Test for 76xx */
/*fylood
	ov->primary_i2c_slave = OV7xx0_SID;
	if (ov51x_set_slave_ids(ov, OV7xx0_SID) < 0)
		goto error;
*/

	/* The OV519 must be more aggressive about sensor detection since
	 * I2C write will never fail if the sensor is not present. We have
	 * to try to initialize the sensor to detect its presence */

//      info("ov530_configure:4");
	if (init_ov_sensor(ov) < 0) {
		err("Failed to configure OV7xx0");
		goto error;
	} else {
//              info("ov530_configure:5");
		if (ov7xx0_configure(ov) < 0) {
			err("Failed to configure OV7xx0");
			goto error;
		}
	}

	return 0;

      error:
	err("OV519 Config failed");

	return -EBUSY;
}

static int init_sensor_176x144_7670(struct usb_ov511 *ov)
{
	int rc;
	//usb setting init
	reg_w_mask(ov, 0x5d, 0x03, 0xff);
	reg_w_mask(ov, 0x53, 0x9b, 0xff);
	reg_w_mask(ov, 0x54, 0x0f, 0xff);
	reg_w_mask(ov, 0xa2, 0x20, 0xff);
	reg_w_mask(ov, 0xa3, 0x18, 0xff);
	reg_w_mask(ov, 0xa4, 0x27, 0xff);
	reg_w_mask(ov, 0xa5, 0x27, 0xff);
	reg_w_mask(ov, 0x37, 0x00, 0xff);
	reg_w_mask(ov, 0x55, 0x02, 0xff);
	reg_w_mask(ov, 0x59, 0x04, 0xff);
	reg_w_mask(ov, 0x20, 0x0c, 0xff);
	reg_w_mask(ov, 0x21, 0x38, 0xff);
	reg_w_mask(ov, 0x22, 0x1d, 0xff);
	reg_w_mask(ov, 0x17, 0x50, 0xff);
	reg_w_mask(ov, 0x37, 0x00, 0xff);
	reg_w_mask(ov, 0x40, 0xff, 0xff);
	reg_w_mask(ov, 0x46, 0x00, 0xff);
	reg_w_mask(ov, 0xa0, 0x3f, 0xff);

	//camera setting
	i2c_w_mask(ov, 0x12, 0x80, 0xff);
	i2c_w_mask(ov, 0x11, 0x00, 0xff);
	i2c_w_mask(ov, 0x1e, 0x01, 0xff);
	i2c_w_mask(ov, 0x3a, 0x04, 0xff);
	i2c_w_mask(ov, 0x12, 0x00, 0xff);
	i2c_w_mask(ov, 0x17, 0x13, 0xff);
	i2c_w_mask(ov, 0x18, 0x01, 0xff);
	i2c_w_mask(ov, 0x32, 0xb6, 0xff);
	i2c_w_mask(ov, 0x19, 0x02, 0xff);
	i2c_w_mask(ov, 0x1a, 0x7a, 0xff);
	i2c_w_mask(ov, 0x03, 0x0a, 0xff);
	i2c_w_mask(ov, 0x0c, 0x00, 0xff);
	i2c_w_mask(ov, 0x3e, 0x00, 0xff);
	i2c_w_mask(ov, 0x70, 0x3a, 0xff);
	i2c_w_mask(ov, 0x71, 0x35, 0xff);
	i2c_w_mask(ov, 0x72, 0x11, 0xff);
	i2c_w_mask(ov, 0x73, 0xf0, 0xff);
	i2c_w_mask(ov, 0xa2, 0x02, 0xff);
	i2c_w_mask(ov, 0x7a, 0x20, 0xff);
	i2c_w_mask(ov, 0x7b, 0x1c, 0xff);
	i2c_w_mask(ov, 0x7c, 0x28, 0xff);
	i2c_w_mask(ov, 0x7d, 0x3c, 0xff);
	i2c_w_mask(ov, 0x7e, 0x5a, 0xff);
	i2c_w_mask(ov, 0x7f, 0x68, 0xff);
	i2c_w_mask(ov, 0x80, 0x76, 0xff);
	i2c_w_mask(ov, 0x81, 0x80, 0xff);
	i2c_w_mask(ov, 0x82, 0x88, 0xff);
	i2c_w_mask(ov, 0x83, 0x8f, 0xff);
	i2c_w_mask(ov, 0x84, 0x96, 0xff);
	i2c_w_mask(ov, 0x85, 0xa3, 0xff);
	i2c_w_mask(ov, 0x86, 0xaf, 0xff);
	i2c_w_mask(ov, 0x87, 0xc4, 0xff);
	i2c_w_mask(ov, 0x88, 0xd7, 0xff);
	i2c_w_mask(ov, 0x89, 0xe8, 0xff);
	i2c_w_mask(ov, 0x13, 0xe0, 0xff);
	i2c_w_mask(ov, 0x00, 0x00, 0xff);
	i2c_w_mask(ov, 0x10, 0x00, 0xff);
	i2c_w_mask(ov, 0x0d, 0x40, 0xff);
	i2c_w_mask(ov, 0x14, 0x38, 0xff);
	i2c_w_mask(ov, 0xa5, 0x05, 0xff);
	i2c_w_mask(ov, 0xab, 0x07, 0xff);
	i2c_w_mask(ov, 0x24, 0x95, 0xff);
	i2c_w_mask(ov, 0x25, 0x33, 0xff);
	i2c_w_mask(ov, 0x26, 0xe3, 0xff);
	i2c_w_mask(ov, 0x9f, 0x78, 0xff);
	i2c_w_mask(ov, 0xa0, 0x68, 0xff);
	i2c_w_mask(ov, 0xa1, 0x0b, 0xff);
	i2c_w_mask(ov, 0xa6, 0xd8, 0xff);
	i2c_w_mask(ov, 0xa7, 0xd8, 0xff);
	i2c_w_mask(ov, 0xa8, 0xf0, 0xff);
	i2c_w_mask(ov, 0xa9, 0x90, 0xff);
	i2c_w_mask(ov, 0xaa, 0x94, 0xff);
	i2c_w_mask(ov, 0x13, 0xe5, 0xff);
	i2c_w_mask(ov, 0x0e, 0x61, 0xff);
	i2c_w_mask(ov, 0x0f, 0x4b, 0xff);
	i2c_w_mask(ov, 0x16, 0x02, 0xff);
	i2c_w_mask(ov, 0x21, 0x02, 0xff);
	i2c_w_mask(ov, 0x22, 0x91, 0xff);
	i2c_w_mask(ov, 0x29, 0x07, 0xff);
	i2c_w_mask(ov, 0x33, 0x03, 0xff);
	i2c_w_mask(ov, 0x35, 0x0b, 0xff);
	i2c_w_mask(ov, 0x37, 0x1c, 0xff);
	i2c_w_mask(ov, 0x38, 0x71, 0xff);
	i2c_w_mask(ov, 0x3c, 0x78, 0xff);
	i2c_w_mask(ov, 0x4d, 0x40, 0xff);
	i2c_w_mask(ov, 0x4e, 0x20, 0xff);
	i2c_w_mask(ov, 0x69, 0x55, 0xff);
	i2c_w_mask(ov, 0x6b, 0x4a, 0xff);
	i2c_w_mask(ov, 0x74, 0x19, 0xff);
	i2c_w_mask(ov, 0x8d, 0x4f, 0xff);
	i2c_w_mask(ov, 0x8e, 0x00, 0xff);
	i2c_w_mask(ov, 0x8f, 0x00, 0xff);
	i2c_w_mask(ov, 0x90, 0x00, 0xff);
	i2c_w_mask(ov, 0x91, 0x00, 0xff);
	i2c_w_mask(ov, 0x96, 0x00, 0xff);
	i2c_w_mask(ov, 0x9a, 0x80, 0xff);
	i2c_w_mask(ov, 0xb0, 0x8c, 0xff);
	i2c_w_mask(ov, 0xb1, 0x0c, 0xff);
	i2c_w_mask(ov, 0xb2, 0x0e, 0xff);
	i2c_w_mask(ov, 0xb3, 0x82, 0xff);
	i2c_w_mask(ov, 0xb8, 0x0a, 0xff);
	i2c_w_mask(ov, 0x43, 0x14, 0xff);
	i2c_w_mask(ov, 0x44, 0xf0, 0xff);
	i2c_w_mask(ov, 0x45, 0x34, 0xff);
	i2c_w_mask(ov, 0x46, 0x58, 0xff);
	i2c_w_mask(ov, 0x47, 0x28, 0xff);
	i2c_w_mask(ov, 0x48, 0x3a, 0xff);
	i2c_w_mask(ov, 0x59, 0x88, 0xff);
	i2c_w_mask(ov, 0x5a, 0x88, 0xff);
	i2c_w_mask(ov, 0x5b, 0x44, 0xff);
	i2c_w_mask(ov, 0x5c, 0x67, 0xff);
	i2c_w_mask(ov, 0x5d, 0x49, 0xff);
	i2c_w_mask(ov, 0x5e, 0x0e, 0xff);
	i2c_w_mask(ov, 0x6c, 0x0a, 0xff);
	i2c_w_mask(ov, 0x6d, 0x55, 0xff);
	i2c_w_mask(ov, 0x6e, 0x11, 0xff);
	i2c_w_mask(ov, 0x6f, 0x9f, 0xff);
	i2c_w_mask(ov, 0x6a, 0x40, 0xff);
	i2c_w_mask(ov, 0x01, 0x40, 0xff);
	i2c_w_mask(ov, 0x02, 0x40, 0xff);
	i2c_w_mask(ov, 0x13, 0xe7, 0xff);
	i2c_w_mask(ov, 0x4f, 0x80, 0xff);
	i2c_w_mask(ov, 0x50, 0x80, 0xff);
	i2c_w_mask(ov, 0x51, 0x00, 0xff);
	i2c_w_mask(ov, 0x52, 0x22, 0xff);
	i2c_w_mask(ov, 0x53, 0x5e, 0xff);
	i2c_w_mask(ov, 0x54, 0x80, 0xff);
	i2c_w_mask(ov, 0x58, 0x9e, 0xff);
	i2c_w_mask(ov, 0x41, 0x08, 0xff);
	i2c_w_mask(ov, 0x3f, 0x00, 0xff);
	i2c_w_mask(ov, 0x75, 0x04, 0xff);
	i2c_w_mask(ov, 0x76, 0x61, 0xff);
	i2c_w_mask(ov, 0x4c, 0x00, 0xff);
	i2c_w_mask(ov, 0x77, 0x01, 0xff);
	i2c_w_mask(ov, 0x3d, 0xc2, 0xff);
	i2c_w_mask(ov, 0x4b, 0x09, 0xff);
	i2c_w_mask(ov, 0xc9, 0x60, 0xff);
	i2c_w_mask(ov, 0x41, 0x38, 0xff);
	i2c_w_mask(ov, 0x56, 0x40, 0xff);
	i2c_w_mask(ov, 0x34, 0x11, 0xff);
	i2c_w_mask(ov, 0x3b, 0x12, 0xff);
	i2c_w_mask(ov, 0xa4, 0x88, 0xff);
	i2c_w_mask(ov, 0x96, 0x00, 0xff);
	i2c_w_mask(ov, 0x97, 0x30, 0xff);
	i2c_w_mask(ov, 0x98, 0x20, 0xff);
	i2c_w_mask(ov, 0x99, 0x20, 0xff);
	i2c_w_mask(ov, 0x9a, 0x84, 0xff);
	i2c_w_mask(ov, 0x9b, 0x29, 0xff);
	i2c_w_mask(ov, 0x9c, 0x03, 0xff);
	i2c_w_mask(ov, 0x9d, 0x4c, 0xff);
	i2c_w_mask(ov, 0x9e, 0x3f, 0xff);
	i2c_w_mask(ov, 0x78, 0x04, 0xff);
	i2c_w_mask(ov, 0x79, 0x01, 0xff);
	i2c_w_mask(ov, 0xc8, 0xf0, 0xff);
	i2c_w_mask(ov, 0x79, 0x0f, 0xff);
	i2c_w_mask(ov, 0xc8, 0x20, 0xff);
	i2c_w_mask(ov, 0x79, 0x10, 0xff);
	i2c_w_mask(ov, 0xc8, 0x7e, 0xff);
	i2c_w_mask(ov, 0x79, 0x0b, 0xff);
	i2c_w_mask(ov, 0xc8, 0x01, 0xff);
	i2c_w_mask(ov, 0x79, 0x0c, 0xff);
	i2c_w_mask(ov, 0xc8, 0x07, 0xff);
	i2c_w_mask(ov, 0x79, 0x0d, 0xff);
	i2c_w_mask(ov, 0xc8, 0x20, 0xff);
	i2c_w_mask(ov, 0x79, 0x09, 0xff);
	i2c_w_mask(ov, 0xc8, 0x80, 0xff);
	i2c_w_mask(ov, 0x79, 0x02, 0xff);
	i2c_w_mask(ov, 0xc8, 0xc0, 0xff);
	i2c_w_mask(ov, 0x79, 0x03, 0xff);
	i2c_w_mask(ov, 0xc8, 0x40, 0xff);
	i2c_w_mask(ov, 0x79, 0x05, 0xff);
	i2c_w_mask(ov, 0xc8, 0x30, 0xff);
	i2c_w_mask(ov, 0x79, 0x26, 0xff);

	i2c_w_mask(ov, 0x1e, 0x01, 0xff);
	i2c_w_mask(ov, 0x17, 0x13, 0xff);
	i2c_w_mask(ov, 0x18, 0x01, 0xff);
	i2c_w_mask(ov, 0x32, 0xb6, 0xff);
	i2c_w_mask(ov, 0x0c, 0x00, 0xff);
	i2c_w_mask(ov, 0x3e, 0x00, 0xff);
	i2c_w_mask(ov, 0x73, 0xf0, 0xff);
	i2c_w_mask(ov, 0x3b, 0x00, 0xff);
	i2c_w_mask(ov, 0x7a, 0x1e, 0xff);
	i2c_w_mask(ov, 0x7b, 0x08, 0xff);
	i2c_w_mask(ov, 0x7c, 0x0e, 0xff);
	i2c_w_mask(ov, 0x7d, 0x1e, 0xff);
	i2c_w_mask(ov, 0x7e, 0x3f, 0xff);
	i2c_w_mask(ov, 0x7f, 0x4e, 0xff);
	i2c_w_mask(ov, 0x80, 0x5b, 0xff);
	i2c_w_mask(ov, 0x81, 0x68, 0xff);
	i2c_w_mask(ov, 0x82, 0x75, 0xff);
	i2c_w_mask(ov, 0x83, 0x7f, 0xff);
	i2c_w_mask(ov, 0x84, 0x89, 0xff);
	i2c_w_mask(ov, 0x85, 0x9a, 0xff);
	i2c_w_mask(ov, 0x86, 0xa8, 0xff);
	i2c_w_mask(ov, 0x87, 0xc1, 0xff);
	i2c_w_mask(ov, 0x88, 0xd5, 0xff);
	i2c_w_mask(ov, 0x89, 0xe9, 0xff);
	i2c_w_mask(ov, 0x4f, 0x80, 0xff);
	i2c_w_mask(ov, 0x50, 0x80, 0xff);
	i2c_w_mask(ov, 0x51, 0x00, 0xff);
	i2c_w_mask(ov, 0x52, 0x22, 0xff);
	i2c_w_mask(ov, 0x53, 0x5e, 0xff);
	i2c_w_mask(ov, 0x54, 0x80, 0xff);
	i2c_w_mask(ov, 0x3f, 0x00, 0xff);
	i2c_w_mask(ov, 0x4c, 0x00, 0xff);
	i2c_w_mask(ov, 0x77, 0x01, 0xff);
	i2c_w_mask(ov, 0x41, 0x38, 0xff);
	i2c_w_mask(ov, 0x55, 0x10, 0xff);
	i2c_w_mask(ov, 0x56, 0x40, 0xff);
	i2c_w_mask(ov, 0x79, 0x01, 0xff);
	i2c_w_mask(ov, 0xc8, 0xf0, 0xff);
	i2c_w_mask(ov, 0x79, 0x0f, 0xff);
	i2c_w_mask(ov, 0xc8, 0x00, 0xff);
	i2c_w_mask(ov, 0x79, 0x10, 0xff);
	i2c_w_mask(ov, 0xc8, 0x7e, 0xff);
	i2c_w_mask(ov, 0x79, 0x0a, 0xff);
	i2c_w_mask(ov, 0xc8, 0x80, 0xff);
	i2c_w_mask(ov, 0x79, 0x0b, 0xff);
	i2c_w_mask(ov, 0xc8, 0x01, 0xff);
	i2c_w_mask(ov, 0x79, 0x0c, 0xff);
	i2c_w_mask(ov, 0xc8, 0x0f, 0xff);
	i2c_w_mask(ov, 0x79, 0x0d, 0xff);
	i2c_w_mask(ov, 0xc8, 0x20, 0xff);
	i2c_w_mask(ov, 0x79, 0x09, 0xff);
	i2c_w_mask(ov, 0xc8, 0x80, 0xff);
	i2c_w_mask(ov, 0x79, 0x02, 0xff);
	i2c_w_mask(ov, 0xc8, 0xc0, 0xff);
	i2c_w_mask(ov, 0x79, 0x03, 0xff);
	i2c_w_mask(ov, 0xc8, 0x40, 0xff);
	i2c_w_mask(ov, 0x79, 0x05, 0xff);
	i2c_w_mask(ov, 0xc8, 0x30, 0xff);
	i2c_w_mask(ov, 0x79, 0x26, 0xff);
	i2c_w_mask(ov, 0x3b, 0x0a, 0xff);

	//176x144 usb setting init
	reg_w_mask(ov, 0x10, 0x0a, 0xff);
	reg_w_mask(ov, 0x11, 0x0f, 0xff);
	reg_w_mask(ov, 0x12, 0x00, 0xff);
	reg_w_mask(ov, 0x13, 0x00, 0xff);
	reg_w_mask(ov, 0x14, 0x00, 0xff);
	reg_w_mask(ov, 0x15, 0x00, 0xff);
	reg_w_mask(ov, 0x16, 0x11, 0xff);
	reg_w_mask(ov, 0x20, 0x0c, 0xff);
	reg_w_mask(ov, 0x25, 0x03, 0xff);
	reg_w_mask(ov, 0x26, 0x00, 0xff);

	i2c_w_mask(ov, 0x3a, 0x04, 0xff);
	i2c_w_mask(ov, 0x12, 0x20, 0xff);
	i2c_w_mask(ov, 0x32, 0x80, 0xff);
	i2c_w_mask(ov, 0x17, 0x16, 0xff);
	i2c_w_mask(ov, 0x18, 0x04, 0xff);
	i2c_w_mask(ov, 0x19, 0x02, 0xff);
	i2c_w_mask(ov, 0x1a, 0x7a, 0xff);
	i2c_w_mask(ov, 0x03, 0x0a, 0xff);
	i2c_w_mask(ov, 0x0c, 0x04, 0xff);
	i2c_w_mask(ov, 0x3e, 0x19, 0xff);
	i2c_w_mask(ov, 0x73, 0xf1, 0xff);
	i2c_w_mask(ov, 0xa5, 0x01, 0xff);
	i2c_w_mask(ov, 0xab, 0x03, 0xff);

	//10fps
	reg_w_mask(ov, 0x23, 0xff, 0xff);

	i2c_w_mask(ov, 0x11, 0x00, 0xff);
//            i2c_w_mask(ov, 0x11, 0x02, 0xff);
	i2c_w_mask(ov, 0x9d, 0x99, 0xff);
	i2c_w_mask(ov, 0x9e, 0x7f, 0xff);
	i2c_w_mask(ov, 0x3a, 0x04, 0xff);
	i2c_w_mask(ov, 0x12, 0x20, 0xff);
	i2c_w_mask(ov, 0x32, 0x80, 0xff);
	i2c_w_mask(ov, 0x17, 0x16, 0xff);
	i2c_w_mask(ov, 0x18, 0x04, 0xff);
	i2c_w_mask(ov, 0x19, 0x02, 0xff);
	i2c_w_mask(ov, 0x1a, 0x7a, 0xff);
	i2c_w_mask(ov, 0x03, 0x0a, 0xff);
	i2c_w_mask(ov, 0x0c, 0x04, 0xff);
	i2c_w_mask(ov, 0x3e, 0x19, 0xff);
	i2c_w_mask(ov, 0x73, 0xf1, 0xff);
	
	return 0;
}

static int init_sensor_qvga_7670(struct usb_ov511 *ov)
{
	int rc;
	//usb setting init
	rc = reg_w_mask(ov, 0x5d, 0x03, 0xff);
	rc = reg_w_mask(ov, 0x53, 0x9b, 0xff);
	rc = reg_w_mask(ov, 0x54, 0x0f, 0xff);
	rc = reg_w_mask(ov, 0xa2, 0x20, 0xff);
	rc = reg_w_mask(ov, 0xa3, 0x18, 0xff);
//            reg_w_mask(ov, 0xa4, 0x27, 0xff );
//            reg_w_mask(ov, 0xa5, 0x27, 0xff );
	rc = reg_w_mask(ov, 0xa4, 0x10, 0xff);
	rc = reg_w_mask(ov, 0xa5, 0x10, 0xff);
	rc = reg_w_mask(ov, 0x37, 0x00, 0xff);
	rc = reg_w_mask(ov, 0x55, 0x02, 0xff);
	rc = reg_w_mask(ov, 0x59, 0x04, 0xff);
	rc = reg_w_mask(ov, 0x20, 0x0c, 0xff);
	rc = reg_w_mask(ov, 0x21, 0x38, 0xff);
	rc = reg_w_mask(ov, 0x22, 0x1d, 0xff);
	rc = reg_w_mask(ov, 0x17, 0x50, 0xff);
	rc = reg_w_mask(ov, 0x37, 0x00, 0xff);
	rc = reg_w_mask(ov, 0x40, 0xff, 0xff);
	rc = reg_w_mask(ov, 0x46, 0x00, 0xff);
	rc = reg_w_mask(ov, 0xa0, 0x3f, 0xff);

	//camera setting
	rc = i2c_w_mask(ov, 0x12, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x11, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x1e, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0x3a, 0x04, 0xff);
	rc = i2c_w_mask(ov, 0x12, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x17, 0x13, 0xff);
	rc = i2c_w_mask(ov, 0x18, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0x32, 0xb6, 0xff);
	rc = i2c_w_mask(ov, 0x19, 0x02, 0xff);
	rc = i2c_w_mask(ov, 0x1a, 0x7a, 0xff);
	rc = i2c_w_mask(ov, 0x03, 0x0a, 0xff);
	rc = i2c_w_mask(ov, 0x0c, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x3e, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x70, 0x3a, 0xff);
	rc = i2c_w_mask(ov, 0x71, 0x35, 0xff);
	rc = i2c_w_mask(ov, 0x72, 0x11, 0xff);
	rc = i2c_w_mask(ov, 0x73, 0xf0, 0xff);
	rc = i2c_w_mask(ov, 0xa2, 0x02, 0xff);
	rc = i2c_w_mask(ov, 0x7a, 0x20, 0xff);
	rc = i2c_w_mask(ov, 0x7b, 0x1c, 0xff);
	rc = i2c_w_mask(ov, 0x7c, 0x28, 0xff);
	rc = i2c_w_mask(ov, 0x7d, 0x3c, 0xff);
	rc = i2c_w_mask(ov, 0x7e, 0x5a, 0xff);
	rc = i2c_w_mask(ov, 0x7f, 0x68, 0xff);
	rc = i2c_w_mask(ov, 0x80, 0x76, 0xff);
	rc = i2c_w_mask(ov, 0x81, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x82, 0x88, 0xff);
	rc = i2c_w_mask(ov, 0x83, 0x8f, 0xff);
	rc = i2c_w_mask(ov, 0x84, 0x96, 0xff);
	rc = i2c_w_mask(ov, 0x85, 0xa3, 0xff);
	rc = i2c_w_mask(ov, 0x86, 0xaf, 0xff);
	rc = i2c_w_mask(ov, 0x87, 0xc4, 0xff);
	rc = i2c_w_mask(ov, 0x88, 0xd7, 0xff);
	rc = i2c_w_mask(ov, 0x89, 0xe8, 0xff);
	rc = i2c_w_mask(ov, 0x13, 0xe0, 0xff);
	rc = i2c_w_mask(ov, 0x00, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x10, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x0d, 0x40, 0xff);
	rc = i2c_w_mask(ov, 0x14, 0x38, 0xff);
	rc = i2c_w_mask(ov, 0xa5, 0x05, 0xff);
	rc = i2c_w_mask(ov, 0xab, 0x07, 0xff);
	rc = i2c_w_mask(ov, 0x24, 0x95, 0xff);
	rc = i2c_w_mask(ov, 0x25, 0x33, 0xff);
	rc = i2c_w_mask(ov, 0x26, 0xe3, 0xff);
	rc = i2c_w_mask(ov, 0x9f, 0x78, 0xff);
	rc = i2c_w_mask(ov, 0xa0, 0x68, 0xff);
	rc = i2c_w_mask(ov, 0xa1, 0x0b, 0xff);
	rc = i2c_w_mask(ov, 0xa6, 0xd8, 0xff);
	rc = i2c_w_mask(ov, 0xa7, 0xd8, 0xff);
	rc = i2c_w_mask(ov, 0xa8, 0xf0, 0xff);
	rc = i2c_w_mask(ov, 0xa9, 0x90, 0xff);
	rc = i2c_w_mask(ov, 0xaa, 0x94, 0xff);
	rc = i2c_w_mask(ov, 0x13, 0xe5, 0xff);
	rc = i2c_w_mask(ov, 0x0e, 0x61, 0xff);
	rc = i2c_w_mask(ov, 0x0f, 0x4b, 0xff);
	rc = i2c_w_mask(ov, 0x16, 0x02, 0xff);
	rc = i2c_w_mask(ov, 0x21, 0x02, 0xff);
	rc = i2c_w_mask(ov, 0x22, 0x91, 0xff);
	rc = i2c_w_mask(ov, 0x29, 0x07, 0xff);
	rc = i2c_w_mask(ov, 0x33, 0x03, 0xff);
	rc = i2c_w_mask(ov, 0x35, 0x0b, 0xff);
	rc = i2c_w_mask(ov, 0x37, 0x1c, 0xff);
	rc = i2c_w_mask(ov, 0x38, 0x71, 0xff);
	rc = i2c_w_mask(ov, 0x3c, 0x78, 0xff);
	rc = i2c_w_mask(ov, 0x4d, 0x40, 0xff);
	rc = i2c_w_mask(ov, 0x4e, 0x20, 0xff);
	rc = i2c_w_mask(ov, 0x69, 0x55, 0xff);
	rc = i2c_w_mask(ov, 0x6b, 0x4a, 0xff);
	rc = i2c_w_mask(ov, 0x74, 0x19, 0xff);
	rc = i2c_w_mask(ov, 0x8d, 0x4f, 0xff);
	rc = i2c_w_mask(ov, 0x8e, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x8f, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x90, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x91, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x96, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x9a, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0xb0, 0x8c, 0xff);
	rc = i2c_w_mask(ov, 0xb1, 0x0c, 0xff);
	rc = i2c_w_mask(ov, 0xb2, 0x0e, 0xff);
	rc = i2c_w_mask(ov, 0xb3, 0x82, 0xff);
	rc = i2c_w_mask(ov, 0xb8, 0x0a, 0xff);
	rc = i2c_w_mask(ov, 0x43, 0x14, 0xff);
	rc = i2c_w_mask(ov, 0x44, 0xf0, 0xff);
	rc = i2c_w_mask(ov, 0x45, 0x34, 0xff);
	rc = i2c_w_mask(ov, 0x46, 0x58, 0xff);
	rc = i2c_w_mask(ov, 0x47, 0x28, 0xff);
	rc = i2c_w_mask(ov, 0x48, 0x3a, 0xff);
	rc = i2c_w_mask(ov, 0x59, 0x88, 0xff);
	rc = i2c_w_mask(ov, 0x5a, 0x88, 0xff);
	rc = i2c_w_mask(ov, 0x5b, 0x44, 0xff);
	rc = i2c_w_mask(ov, 0x5c, 0x67, 0xff);
	rc = i2c_w_mask(ov, 0x5d, 0x49, 0xff);
	rc = i2c_w_mask(ov, 0x5e, 0x0e, 0xff);
	rc = i2c_w_mask(ov, 0x6c, 0x0a, 0xff);
	rc = i2c_w_mask(ov, 0x6d, 0x55, 0xff);
	rc = i2c_w_mask(ov, 0x6e, 0x11, 0xff);
	rc = i2c_w_mask(ov, 0x6f, 0x9f, 0xff);
	rc = i2c_w_mask(ov, 0x6a, 0x40, 0xff);
	rc = i2c_w_mask(ov, 0x01, 0x40, 0xff);
	rc = i2c_w_mask(ov, 0x02, 0x40, 0xff);
	rc = i2c_w_mask(ov, 0x13, 0xe7, 0xff);
	rc = i2c_w_mask(ov, 0x4f, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x50, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x51, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x52, 0x22, 0xff);
	rc = i2c_w_mask(ov, 0x53, 0x5e, 0xff);
	rc = i2c_w_mask(ov, 0x54, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x58, 0x9e, 0xff);
	rc = i2c_w_mask(ov, 0x41, 0x08, 0xff);
	rc = i2c_w_mask(ov, 0x3f, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x75, 0x04, 0xff);
	rc = i2c_w_mask(ov, 0x76, 0x61, 0xff);
	rc = i2c_w_mask(ov, 0x4c, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x77, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0x3d, 0xc2, 0xff);
	rc = i2c_w_mask(ov, 0x4b, 0x09, 0xff);
	rc = i2c_w_mask(ov, 0xc9, 0x60, 0xff);
	rc = i2c_w_mask(ov, 0x41, 0x38, 0xff);
	rc = i2c_w_mask(ov, 0x56, 0x40, 0xff);
	rc = i2c_w_mask(ov, 0x34, 0x11, 0xff);
	rc = i2c_w_mask(ov, 0x3b, 0x06, 0xff);	//select bd50st(0x9d)ad banding filter value
	rc = i2c_w_mask(ov, 0xa4, 0x88, 0xff);
	rc = i2c_w_mask(ov, 0x96, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x97, 0x30, 0xff);
	rc = i2c_w_mask(ov, 0x98, 0x20, 0xff);
	rc = i2c_w_mask(ov, 0x99, 0x20, 0xff);
	rc = i2c_w_mask(ov, 0x9a, 0x84, 0xff);
	rc = i2c_w_mask(ov, 0x9b, 0x29, 0xff);
	rc = i2c_w_mask(ov, 0x9c, 0x03, 0xff);
	rc = i2c_w_mask(ov, 0x9d, 0xff, 0xff);
	rc = i2c_w_mask(ov, 0x9e, 0xff, 0xff);
	rc = i2c_w_mask(ov, 0x78, 0x04, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0xf0, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x0f, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x20, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x10, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x7e, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x0b, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x0c, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x07, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x0d, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x20, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x09, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x02, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0xc0, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x03, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x40, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x05, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x30, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x26, 0xff);

	rc = i2c_w_mask(ov, 0x1e, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0x17, 0x13, 0xff);
	rc = i2c_w_mask(ov, 0x18, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0x32, 0xb6, 0xff);
	rc = i2c_w_mask(ov, 0x0c, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x3e, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x73, 0xf0, 0xff);
	rc = i2c_w_mask(ov, 0x3b, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x7a, 0x1e, 0xff);
	rc = i2c_w_mask(ov, 0x7b, 0x08, 0xff);
	rc = i2c_w_mask(ov, 0x7c, 0x0e, 0xff);
	rc = i2c_w_mask(ov, 0x7d, 0x1e, 0xff);
	rc = i2c_w_mask(ov, 0x7e, 0x3f, 0xff);
	rc = i2c_w_mask(ov, 0x7f, 0x4e, 0xff);
	rc = i2c_w_mask(ov, 0x80, 0x5b, 0xff);
	rc = i2c_w_mask(ov, 0x81, 0x68, 0xff);
	rc = i2c_w_mask(ov, 0x82, 0x75, 0xff);
	rc = i2c_w_mask(ov, 0x83, 0x7f, 0xff);
	rc = i2c_w_mask(ov, 0x84, 0x89, 0xff);
	rc = i2c_w_mask(ov, 0x85, 0x9a, 0xff);
	rc = i2c_w_mask(ov, 0x86, 0xa8, 0xff);
	rc = i2c_w_mask(ov, 0x87, 0xc1, 0xff);
	rc = i2c_w_mask(ov, 0x88, 0xd5, 0xff);
	rc = i2c_w_mask(ov, 0x89, 0xe9, 0xff);
	rc = i2c_w_mask(ov, 0x4f, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x50, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x51, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x52, 0x22, 0xff);
	rc = i2c_w_mask(ov, 0x53, 0x5e, 0xff);
	rc = i2c_w_mask(ov, 0x54, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x3f, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x4c, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x77, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0x41, 0x38, 0xff);
	rc = i2c_w_mask(ov, 0x55, 0x10, 0xff);
	rc = i2c_w_mask(ov, 0x56, 0x40, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0xf0, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x0f, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x10, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x7e, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x0a, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x0b, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x01, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x0c, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x0f, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x0d, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x20, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x09, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x02, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0xc0, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x03, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x40, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x05, 0xff);
	rc = i2c_w_mask(ov, 0xc8, 0x30, 0xff);
	rc = i2c_w_mask(ov, 0x79, 0x26, 0xff);
	rc = i2c_w_mask(ov, 0x3b, 0x0a, 0xff);

	//320x240 usb setting init
	rc = reg_w_mask(ov, 0x10, 0x14, 0xff);
	rc = reg_w_mask(ov, 0x11, 0x1e, 0xff);
	rc = reg_w_mask(ov, 0x12, 0x00, 0xff);
	rc = reg_w_mask(ov, 0x13, 0x00, 0xff);
	rc = reg_w_mask(ov, 0x14, 0x00, 0xff);
	rc = reg_w_mask(ov, 0x15, 0x00, 0xff);
	rc = reg_w_mask(ov, 0x16, 0x00, 0xff);
	rc = reg_w_mask(ov, 0x20, 0x0c, 0xff);
	rc = reg_w_mask(ov, 0x25, 0x01, 0xff);
	rc = reg_w_mask(ov, 0x26, 0x00, 0xff);

	rc = i2c_w_mask(ov, 0x3a, 0x04, 0xff);
	rc = i2c_w_mask(ov, 0x12, 0x20, 0xff);
	rc = i2c_w_mask(ov, 0x32, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x17, 0x16, 0xff);
	rc = i2c_w_mask(ov, 0x18, 0x04, 0xff);
	rc = i2c_w_mask(ov, 0x19, 0x02, 0xff);
	rc = i2c_w_mask(ov, 0x1a, 0x7a, 0xff);
	rc = i2c_w_mask(ov, 0x03, 0x0a, 0xff);
	rc = i2c_w_mask(ov, 0x0c, 0x04, 0xff);
	rc = i2c_w_mask(ov, 0x3e, 0x19, 0xff);
	rc = i2c_w_mask(ov, 0x73, 0xf1, 0xff);
	rc = i2c_w_mask(ov, 0xa5, 0x02, 0xff);
	rc = i2c_w_mask(ov, 0xab, 0x03, 0xff);

	//30fps
	rc = reg_w_mask(ov, 0x23, 0xff, 0xff);
	rc = i2c_w_mask(ov, 0x11, 0x00, 0xff);
	rc = i2c_w_mask(ov, 0x9d, 0x99, 0xff);
	rc = i2c_w_mask(ov, 0x9e, 0x99, 0xff);
	//30fps end

	//15fps
//            reg_w_mask(ov, 0x23, 0x15, 0xff );
//            i2c_w_mask(ov, 0x11, 0x00, 0xff);
//            i2c_w_mask(ov, 0x9d, 0x4c, 0xff);
//            i2c_w_mask(ov, 0x9e, 0x3f, 0xff);
	//15fps end

	//10fps
//            reg_w_mask(ov, 0x23, 0x15, 0xff );
//            i2c_w_mask(ov, 0x11, 0x02, 0xff);
//            i2c_w_mask(ov, 0x9d, 0x4c, 0xff);
//            i2c_w_mask(ov, 0x9e, 0x3f, 0xff);
	//10fps end

	rc = i2c_w_mask(ov, 0x3a, 0x04, 0xff);
	rc = i2c_w_mask(ov, 0x12, 0x20, 0xff);
	rc = i2c_w_mask(ov, 0x32, 0x80, 0xff);
	rc = i2c_w_mask(ov, 0x17, 0x16, 0xff);
	rc = i2c_w_mask(ov, 0x18, 0x04, 0xff);
	rc = i2c_w_mask(ov, 0x19, 0x02, 0xff);
	rc = i2c_w_mask(ov, 0x1a, 0x7a, 0xff);
	rc = i2c_w_mask(ov, 0x03, 0x0a, 0xff);
	rc = i2c_w_mask(ov, 0x0c, 0x04, 0xff);
	rc = i2c_w_mask(ov, 0x3e, 0x19, 0xff);
	rc = i2c_w_mask(ov, 0x73, 0xf1, 0xff);
	
	return 0;
}

//reg_w_mask(struct usb_ov511 *ov,unsigned char reg,unsigned char value,unsigned char mask)
static int init_sensor_vga_7670(struct usb_ov511 *ov)
{
	int rc;
	//usb setting init
	reg_w_mask(ov, 0x5d, 0x03, 0xff);
	if (rc < 0)
		return rc;
	reg_w_mask(ov, 0x53, 0x9b, 0xff);
	if (rc < 0)
		return rc;
	reg_w_mask(ov, 0x54, 0x0f, 0xff);
	if (rc < 0)
		return rc;
	reg_w_mask(ov, 0xa2, 0x20, 0xff);
	if (rc < 0)
		return rc;
	reg_w_mask(ov, 0xa3, 0x18, 0xff);
	if (rc < 0)
		return rc;
	reg_w_mask(ov, 0xa4, 0x10, 0xff);
	reg_w_mask(ov, 0xa5, 0x10, 0xff);
//            reg_w_mask(ov, 0xa4, 0x28, 0xff );
//            reg_w_mask(ov, 0xa5, 0x28, 0xff );
	reg_w_mask(ov, 0x37, 0x00, 0xff);
	reg_w_mask(ov, 0x55, 0x02, 0xff);
	reg_w_mask(ov, 0x59, 0x04, 0xff);
	reg_w_mask(ov, 0x20, 0x0c, 0xff);
	reg_w_mask(ov, 0x21, 0x38, 0xff);
	reg_w_mask(ov, 0x22, 0x1d, 0xff);
	reg_w_mask(ov, 0x17, 0x50, 0xff);
	reg_w_mask(ov, 0x37, 0x00, 0xff);
	reg_w_mask(ov, 0x40, 0xff, 0xff);
	reg_w_mask(ov, 0x46, 0x00, 0xff);
	reg_w_mask(ov, 0xa0, 0x3f, 0xff);

	//camera setting
	i2c_w_mask(ov, 0x12, 0x00, 0xff);
	i2c_w_mask(ov, 0x11, 0x03, 0xff);
	i2c_w_mask(ov, 0x1e, 0x01, 0xff);
	i2c_w_mask(ov, 0x3a, 0x04, 0xff);
	i2c_w_mask(ov, 0x12, 0x00, 0xff);
	i2c_w_mask(ov, 0x17, 0x03, 0xff);
	i2c_w_mask(ov, 0x18, 0x01, 0xff);
	i2c_w_mask(ov, 0x32, 0xb6, 0xff);
	i2c_w_mask(ov, 0x19, 0x02, 0xff);
	i2c_w_mask(ov, 0x1a, 0x7a, 0xff);
	i2c_w_mask(ov, 0x03, 0x0a, 0xff);
	i2c_w_mask(ov, 0x0c, 0x00, 0xff);
	i2c_w_mask(ov, 0x3e, 0x00, 0xff);
	i2c_w_mask(ov, 0x70, 0x3a, 0xff);
	i2c_w_mask(ov, 0x71, 0x35, 0xff);
	i2c_w_mask(ov, 0x72, 0x11, 0xff);
	i2c_w_mask(ov, 0x73, 0xf0, 0xff);
	i2c_w_mask(ov, 0xa2, 0x02, 0xff);
	i2c_w_mask(ov, 0x7a, 0x20, 0xff);
	i2c_w_mask(ov, 0x7b, 0x1c, 0xff);
	i2c_w_mask(ov, 0x7c, 0x28, 0xff);
	i2c_w_mask(ov, 0x7d, 0x3c, 0xff);
	i2c_w_mask(ov, 0x7e, 0x5a, 0xff);
	i2c_w_mask(ov, 0x7f, 0x68, 0xff);
	i2c_w_mask(ov, 0x80, 0x76, 0xff);
	i2c_w_mask(ov, 0x81, 0x80, 0xff);
	i2c_w_mask(ov, 0x82, 0x88, 0xff);
	i2c_w_mask(ov, 0x83, 0x8f, 0xff);
	i2c_w_mask(ov, 0x84, 0x96, 0xff);
	i2c_w_mask(ov, 0x85, 0xa3, 0xff);
	i2c_w_mask(ov, 0x86, 0xaf, 0xff);
	i2c_w_mask(ov, 0x87, 0xc4, 0xff);
	i2c_w_mask(ov, 0x88, 0xd7, 0xff);
	i2c_w_mask(ov, 0x89, 0xe8, 0xff);
	i2c_w_mask(ov, 0x13, 0xe0, 0xff);
	i2c_w_mask(ov, 0x00, 0x00, 0xff);
	i2c_w_mask(ov, 0x10, 0x00, 0xff);
	i2c_w_mask(ov, 0x0d, 0x40, 0xff);
	i2c_w_mask(ov, 0x14, 0x38, 0xff);
	i2c_w_mask(ov, 0xa5, 0x05, 0xff);
	i2c_w_mask(ov, 0xab, 0x07, 0xff);
	i2c_w_mask(ov, 0x24, 0x95, 0xff);
	i2c_w_mask(ov, 0x25, 0x33, 0xff);
	i2c_w_mask(ov, 0x26, 0xe3, 0xff);
	i2c_w_mask(ov, 0x9f, 0x78, 0xff);
	i2c_w_mask(ov, 0xa0, 0x68, 0xff);
	i2c_w_mask(ov, 0xa1, 0x0b, 0xff);
	i2c_w_mask(ov, 0xa6, 0xd8, 0xff);
	i2c_w_mask(ov, 0xa7, 0xd8, 0xff);
	i2c_w_mask(ov, 0xa8, 0xf0, 0xff);
	i2c_w_mask(ov, 0xa9, 0x90, 0xff);
	i2c_w_mask(ov, 0xaa, 0x94, 0xff);
	i2c_w_mask(ov, 0x13, 0xe5, 0xff);
	i2c_w_mask(ov, 0x0e, 0x61, 0xff);
	i2c_w_mask(ov, 0x0f, 0x4b, 0xff);
	i2c_w_mask(ov, 0x16, 0x02, 0xff);
	i2c_w_mask(ov, 0x21, 0x02, 0xff);
	i2c_w_mask(ov, 0x22, 0x91, 0xff);
	i2c_w_mask(ov, 0x29, 0x07, 0xff);
	i2c_w_mask(ov, 0x33, 0x03, 0xff);
	i2c_w_mask(ov, 0x35, 0x0b, 0xff);
	i2c_w_mask(ov, 0x37, 0x1c, 0xff);
	i2c_w_mask(ov, 0x38, 0x71, 0xff);
	i2c_w_mask(ov, 0x3c, 0x78, 0xff);
	i2c_w_mask(ov, 0x4d, 0x40, 0xff);
	i2c_w_mask(ov, 0x4e, 0x20, 0xff);
	i2c_w_mask(ov, 0x69, 0x55, 0xff);
	i2c_w_mask(ov, 0x6b, 0x4a, 0xff);
	i2c_w_mask(ov, 0x74, 0x19, 0xff);
	i2c_w_mask(ov, 0x8d, 0x4f, 0xff);
	i2c_w_mask(ov, 0x8e, 0x00, 0xff);
	i2c_w_mask(ov, 0x8f, 0x00, 0xff);
	i2c_w_mask(ov, 0x90, 0x00, 0xff);
	i2c_w_mask(ov, 0x91, 0x00, 0xff);
	i2c_w_mask(ov, 0x96, 0x00, 0xff);
	i2c_w_mask(ov, 0x9a, 0x80, 0xff);
	i2c_w_mask(ov, 0xb0, 0x8c, 0xff);
	i2c_w_mask(ov, 0xb1, 0x0c, 0xff);
	i2c_w_mask(ov, 0xb2, 0x0e, 0xff);
	i2c_w_mask(ov, 0xb3, 0x82, 0xff);
	i2c_w_mask(ov, 0xb8, 0x0a, 0xff);
	i2c_w_mask(ov, 0x43, 0x14, 0xff);
	i2c_w_mask(ov, 0x44, 0xf0, 0xff);
	i2c_w_mask(ov, 0x45, 0x34, 0xff);
	i2c_w_mask(ov, 0x46, 0x58, 0xff);
	i2c_w_mask(ov, 0x47, 0x28, 0xff);
	i2c_w_mask(ov, 0x48, 0x3a, 0xff);
	i2c_w_mask(ov, 0x59, 0x88, 0xff);
	i2c_w_mask(ov, 0x5a, 0x88, 0xff);
	i2c_w_mask(ov, 0x5b, 0x44, 0xff);
	i2c_w_mask(ov, 0x5c, 0x67, 0xff);
	i2c_w_mask(ov, 0x5d, 0x49, 0xff);
	i2c_w_mask(ov, 0x5e, 0x0e, 0xff);
	i2c_w_mask(ov, 0x6c, 0x0a, 0xff);
	i2c_w_mask(ov, 0x6d, 0x55, 0xff);
	i2c_w_mask(ov, 0x6e, 0x11, 0xff);
	i2c_w_mask(ov, 0x6f, 0x9f, 0xff);
	i2c_w_mask(ov, 0x6a, 0x40, 0xff);
	i2c_w_mask(ov, 0x01, 0x40, 0xff);
	i2c_w_mask(ov, 0x02, 0x40, 0xff);
	i2c_w_mask(ov, 0x13, 0xe7, 0xff);
	i2c_w_mask(ov, 0x4f, 0x80, 0xff);
	i2c_w_mask(ov, 0x50, 0x80, 0xff);
	i2c_w_mask(ov, 0x51, 0x00, 0xff);
	i2c_w_mask(ov, 0x52, 0x22, 0xff);
	i2c_w_mask(ov, 0x53, 0x5e, 0xff);
	i2c_w_mask(ov, 0x54, 0x80, 0xff);
	i2c_w_mask(ov, 0x58, 0x9e, 0xff);
	i2c_w_mask(ov, 0x41, 0x08, 0xff);
	i2c_w_mask(ov, 0x3f, 0x00, 0xff);
	i2c_w_mask(ov, 0x75, 0x05, 0xff);
	i2c_w_mask(ov, 0x76, 0x61, 0xff);
	i2c_w_mask(ov, 0x4c, 0x00, 0xff);
	i2c_w_mask(ov, 0x77, 0x01, 0xff);
	i2c_w_mask(ov, 0x3d, 0xc2, 0xff);
	i2c_w_mask(ov, 0x4b, 0x09, 0xff);
	i2c_w_mask(ov, 0xc9, 0x60, 0xff);
	i2c_w_mask(ov, 0x41, 0x38, 0xff);
	i2c_w_mask(ov, 0x56, 0x40, 0xff);
	i2c_w_mask(ov, 0x34, 0x11, 0xff);
	i2c_w_mask(ov, 0x3b, 0xc2, 0xff);
	i2c_w_mask(ov, 0xa4, 0x88, 0xff);
	i2c_w_mask(ov, 0x96, 0x00, 0xff);
	i2c_w_mask(ov, 0x97, 0x30, 0xff);
	i2c_w_mask(ov, 0x98, 0x20, 0xff);
	i2c_w_mask(ov, 0x99, 0x20, 0xff);
	i2c_w_mask(ov, 0x9a, 0x84, 0xff);
	i2c_w_mask(ov, 0x9b, 0x29, 0xff);
	i2c_w_mask(ov, 0x9c, 0x03, 0xff);
	i2c_w_mask(ov, 0x9d, 0x4c, 0xff);
	i2c_w_mask(ov, 0x9e, 0x3f, 0xff);
	i2c_w_mask(ov, 0x78, 0x04, 0xff);
	i2c_w_mask(ov, 0x79, 0x01, 0xff);
	i2c_w_mask(ov, 0xc8, 0xf0, 0xff);
	i2c_w_mask(ov, 0x79, 0x0f, 0xff);
	i2c_w_mask(ov, 0xc8, 0x20, 0xff);
	i2c_w_mask(ov, 0x79, 0x10, 0xff);
	i2c_w_mask(ov, 0xc8, 0xf0, 0xff);
	i2c_w_mask(ov, 0x79, 0x0f, 0xff);
	i2c_w_mask(ov, 0xc8, 0x20, 0xff);
	i2c_w_mask(ov, 0x79, 0x10, 0xff);
	i2c_w_mask(ov, 0xc8, 0x7e, 0xff);
	i2c_w_mask(ov, 0x79, 0x0b, 0xff);
	i2c_w_mask(ov, 0xc8, 0x01, 0xff);
	i2c_w_mask(ov, 0x79, 0x0c, 0xff);
	i2c_w_mask(ov, 0xc8, 0x07, 0xff);
	i2c_w_mask(ov, 0x79, 0x0d, 0xff);
	i2c_w_mask(ov, 0xc8, 0x20, 0xff);
	i2c_w_mask(ov, 0x79, 0x09, 0xff);
	i2c_w_mask(ov, 0xc8, 0x80, 0xff);
	i2c_w_mask(ov, 0x79, 0x02, 0xff);
	i2c_w_mask(ov, 0xc8, 0xc0, 0xff);
	i2c_w_mask(ov, 0x79, 0x03, 0xff);
	i2c_w_mask(ov, 0xc8, 0x40, 0xff);
	i2c_w_mask(ov, 0x79, 0x05, 0xff);
	i2c_w_mask(ov, 0xc8, 0x30, 0xff);
	i2c_w_mask(ov, 0x79, 0x26, 0xff);

	i2c_w_mask(ov, 0x3b, 0x0a, 0xff);

	//640x280 usb setting init
	reg_w_mask(ov, 0x10, 0x28, 0xff);
	reg_w_mask(ov, 0x11, 0x3c, 0xff);
	reg_w_mask(ov, 0x12, 0x00, 0xff);
	reg_w_mask(ov, 0x13, 0x00, 0xff);
	reg_w_mask(ov, 0x14, 0x00, 0xff);
	reg_w_mask(ov, 0x15, 0x00, 0xff);
	reg_w_mask(ov, 0x16, 0x00, 0xff);
	reg_w_mask(ov, 0x20, 0x0c, 0xff);
	reg_w_mask(ov, 0x25, 0x03, 0xff);
	reg_w_mask(ov, 0x26, 0x00, 0xff);

	//15fps

	i2c_w_mask(ov, 0x11, 0x00, 0xff);

	i2c_w_mask(ov, 0x1e, 0x01, 0xff);
	i2c_w_mask(ov, 0x3a, 0x04, 0xff);	//
	i2c_w_mask(ov, 0x12, 0x00, 0xff);	//
	i2c_w_mask(ov, 0x17, 0x13, 0xff);	//
	i2c_w_mask(ov, 0x18, 0x01, 0xff);	//
	i2c_w_mask(ov, 0x32, 0xb6, 0xff);	//
	i2c_w_mask(ov, 0x19, 0x02, 0xff);	//
	i2c_w_mask(ov, 0x1a, 0x7a, 0xff);	//
	i2c_w_mask(ov, 0x03, 0x0a, 0xff);	//
	i2c_w_mask(ov, 0x0c, 0x00, 0xff);	//
	i2c_w_mask(ov, 0x3e, 0x00, 0xff);	//
	i2c_w_mask(ov, 0x70, 0x3a, 0xff);	//
	i2c_w_mask(ov, 0x71, 0x35, 0xff);	//
	i2c_w_mask(ov, 0x72, 0x11, 0xff);	//
	i2c_w_mask(ov, 0x73, 0xf0, 0xff);	//
	i2c_w_mask(ov, 0xa2, 0x02, 0xff);	//
	
	return 0;
}

static int
ov51x_probe(struct usb_interface *intf, const struct usb_device_id *id)
{
	struct usb_device *dev = interface_to_usbdev(intf);
	struct usb_interface_descriptor *idesc;
	struct usb_ov511 *ov;
	int i;
	int m;			//

	printk("probing for device...\n");

	/* We don't handle multi-config cameras */
	if (dev->descriptor.bNumConfigurations != 1)
		return -ENODEV;

	idesc = &intf->cur_altsetting->desc;

/* 2.2.x compatibility */

	if (idesc->bInterfaceClass != 0xFF)
		return -ENODEV;
	if (idesc->bInterfaceSubClass != 0x00)
		return -ENODEV;

	if ((ov = kmalloc(sizeof(*ov), GFP_KERNEL)) == NULL) {
		err("couldn't kmalloc ov struct");
		goto error_out;
	}

	memset(ov, 0, sizeof(*ov));

	ov->dev = dev;
	ov->iface = idesc->bInterfaceNumber;
	ov->led_policy = led;
	ov->lightfreq = lightfreq;
	ov->num_inputs = 1;	/* Video decoder init functs. change this */
	ov->stop_during_set = !fastset;
	ov->backlight = backlight;
	ov->mirror = mirror;
	ov->auto_brt = autobright;
	ov->auto_gain = autogain;
	ov->auto_exp = autoexp;
	ov->imp = IMP_GENERIC;

	switch (dev->descriptor.idProduct) {
	case PROD_OV4519:
		ov->bridge = BRG_OV519;
		ov->bclass = BCL_OV519;
		break;
	default:
		err("Unknown product ID 0x%04x", dev->descriptor.idProduct);
		goto error;
	}

//      info("USB %s video device found", symbolic(brglist, ov->bridge));
	printk("USB OV530 video device found: %s\n", symbolic(brglist, ov->bridge));

	init_waitqueue_head(&ov->wq);

	init_MUTEX(&ov->lock);	/* to 1 == available */
	init_MUTEX(&ov->buf_lock);
	init_MUTEX(&ov->param_lock);
	init_MUTEX(&ov->i2c_lock);
	init_MUTEX(&ov->cbuf_lock);

	ov->buf_state = BUF_NOT_ALLOCATED;

	if (usb_make_path(dev, ov->usb_path, OV511_USB_PATH_LEN) < 0) {
		err("usb_make_path error");
		goto error;
	}

	/* Allocate control transfer buffer. */
	/* Must be kmalloc()'ed, for DMA compatibility */
	ov->cbuf = kmalloc(OV511_CBUF_SIZE, GFP_KERNEL);
	if (!ov->cbuf)
		goto error;

	switch (ov->bclass) {
	case BCL_OV519:
		if (ov519_configure(ov) < 0)
			goto error;
		break;
	default:
		goto error;
	}

	for (i = 0; i < OV511_NUMFRAMES; i++) {
		ov->frame[i].framenum = i;
		init_waitqueue_head(&ov->frame[i].wq);
	}

	for (i = 0; i < OV511_NUMSBUF; i++) {
		ov->sbuf[i].ov = ov;
		spin_lock_init(&ov->sbuf[i].lock);
		ov->sbuf[i].n = i;
	}

	/* Unnecessary? (This is done on open(). Need to make sure variables
	 * are properly initialized without this before removing it, though). */
//      info("probe:params");
	if (ov51x_set_default_params(ov) < 0)
		goto error;

//      info("probe:params:end");
#ifdef OV511_DEBUG
	if (dump_bridge) {
		if (ov->bclass == BCL_OV511)
			ov511_dump_regs(ov);
		else
			ov518_dump_regs(ov);
	}
#endif

//      info("probe:video_device_alloc");
	ov->vdev = video_device_alloc();
	if (!ov->vdev)
		goto error;

	memcpy(ov->vdev, &vdev_template, sizeof(*ov->vdev));
	ov->vdev->dev = &dev->dev;
//      info("probe:video_set_drvdata");
	video_set_drvdata(ov->vdev, ov);

	for (i = 0; i < OV511_MAX_UNIT_VIDEO; i++) {
		/* Minor 0 cannot be specified; assume user wants autodetect */
		if (unit_video[i] == 0)
			break;

		m = video_register_device(ov->vdev, VFL_TYPE_GRABBER,
					  unit_video[i]);
//              info("probe:video_register_device ok:%d",m);
		if (m >= 0) {
//              if (video_register_device(ov->vdev, VFL_TYPE_GRABBER,unit_video[i]) >= 0) {
			break;
		}
	}

//      info("probe:video_register_device");
	/* Use the next available one */
//      if ((ov->vdev->minor == -1) && video_register_device(ov->vdev, VFL_TYPE_GRABBER, -1) < 0) {
	m = video_register_device(ov->vdev, VFL_TYPE_GRABBER, -1);
//      info("probe:video_register_device -1:%d",m);
	if ((ov->vdev->minor == -1) && m < 0) {
		err("video_register_device failed");
		goto error;
	}

	printk("Device at %s registered to minor %d\n", ov->usb_path,
	       ov->vdev->minor);

	//        init_sensor_vga(ov);
//        init_sensor_qvga(ov);
//        init_sensor_vga_7670(ov);
	//       init_sensor_qvga_7670(ov);
//        init_sensor_176x144_7670(ov);        
	ov51x_led_control(ov, 0);	//led off

	usb_set_intfdata(intf, ov);
	printk("probe finish\n");
	return 0;

      error:
	

	if (ov->vdev) {
		if (-1 == ov->vdev->minor)
			video_device_release(ov->vdev);
		else
			video_unregister_device(ov->vdev);
		ov->vdev = NULL;
	}

	if (ov->cbuf) {
		down(&ov->cbuf_lock);
		kfree(ov->cbuf);
		ov->cbuf = NULL;
		up(&ov->cbuf_lock);
	}

	if (ov) {
		kfree(ov);
		ov = NULL;
	}

      error_out:
	err("Camera initialization failed");
	return -EIO;
}

static void ov51x_disconnect(struct usb_interface *intf)
{
	struct usb_ov511 *ov = usb_get_intfdata(intf);
	int n;

	PDEBUG(3, "");

	usb_set_intfdata(intf, NULL);
	if (!ov)
		return;

	if (ov->vdev)
		video_unregister_device(ov->vdev);

	for (n = 0; n < OV511_NUMFRAMES; n++)
		ov->frame[n].grabstate = FRAME_ERROR;

	ov->curframe = -1;

	/* This will cause the process to request another frame */
	for (n = 0; n < OV511_NUMFRAMES; n++)
		wake_up_interruptible(&ov->frame[n].wq);

	wake_up_interruptible(&ov->wq);

	ov->streaming = 0;
	ov51x_unlink_isoc(ov);

	ov->dev = NULL;

	/* Free the memory */
	if (ov && !ov->user) {
		down(&ov->cbuf_lock);
		kfree(ov->cbuf);
		ov->cbuf = NULL;
		up(&ov->cbuf_lock);

		ov51x_dealloc(ov);
		kfree(ov);
		ov = NULL;
	}

	PDEBUG(3, "Disconnect complete");
}

static struct usb_driver ov511_driver = {
	.name = "ov530",
	.id_table = device_table,
	.probe = ov51x_probe,
	.disconnect = ov51x_disconnect
};

/****************************************************************************
 *
 *  Module routines
 *
 ***************************************************************************/

static int __init usb_ov511_init(void)
{
	printk("ov530+ov7670(ov6680)-V1.3:ov530 USB Camera Driver\n");
	if (usb_register(&ov511_driver) < 0)
		return -1;

	return 0;
}

static void __exit usb_ov511_exit(void)
{
	usb_deregister(&ov511_driver);
}

module_init(usb_ov511_init);
module_exit(usb_ov511_exit);
