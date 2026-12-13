/*
 * MELFAS MMS438/449/458 Touchscreen
 *
 * Copyright (C) 2014 MELFAS Inc.
 *
 *
 * Firmware update functions
 *
 */

#include "melfas_mms400.h"

//ISC Info
#define ISC_PAGE_SIZE				128
#define ISC_MAX_FW_SIZE				0x10000
#define MMS_FW_SECTION_PAGE_SIZE		1024

//ISC Command
#define ISC_CMD_ERASE_ALL			{0xFB,0x4A,0x00,0x15,0x00,0x00}
#define ISC_CMD_ERASE_PAGE			{0xFB,0x4A,0x00,0x8F,0x00,0x00}
#define ISC_CMD_READ_PAGE			{0xFB,0x4A,0x00,0xC2,0x00,0x00}
#define ISC_CMD_WRITE_PAGE			{0xFB,0x4A,0x00,0xA5,0x00,0x00}
#define ISC_CMD_PROGRAM_PAGE			{0xFB,0x4A,0x00,0x54,0x00,0x00}
#define ISC_CMD_READ_STATUS			{0xFB,0x4A,0x36,0xC2,0x00,0x00}
#define ISC_CMD_EXIT				{0xFB,0x4A,0x00,0x66,0x00,0x00}

//ISC Status
#define ISC_STATUS_BUSY				0x96
#define ISC_STATUS_DONE				0xAD

/**
 * Read ISC status
 */
static int mms_isc_read_status(struct mms_ts_info *info)
{
	struct i2c_client *client = info->client;
	u8 cmd[6] =  ISC_CMD_READ_STATUS;
	u8 result = 0;
	int cnt = 100;
	int ret = 0;
	struct i2c_msg msg[2] = {
		{
			.addr = client->addr,
			.flags = 0,
			.buf = cmd,
			.len = 6,
		}, {
			.addr = client->addr,
			.flags = I2C_M_RD,
			.buf = &result,
			.len = 1,
		},
	};

	tsp_debug_dbg(true, &info->client->dev, "%s [START]\n", __func__);

	do {
		if (i2c_transfer(client->adapter, msg, ARRAY_SIZE(msg))!=ARRAY_SIZE(msg)) {
			tsp_debug_err(true, &info->client->dev, "%s [ERROR] i2c_transfer\n", __func__);
			return -1;
		}

		if (result == ISC_STATUS_DONE) {
			ret = 0;
			break;
		} else if (result == ISC_STATUS_BUSY) {
			ret = -1;
			msleep(1);
		} else {
			tsp_debug_err(true, &info->client->dev, "%s [ERROR] wrong value [0x%02X]\n",
				__func__, result);
			ret = -1;
			msleep(1);
		}
	} while (--cnt);

	if (!cnt) {
		tsp_debug_err(true, &info->client->dev,
			"%s [ERROR] count overflow - cnt [%d] status [0x%02X]\n",
			__func__, cnt, result);
		goto ERROR;
	}

	tsp_debug_dbg(true, &info->client->dev, "%s [DONE]\n", __func__);

	return ret;

ERROR:
	return ret;
}

/**
 * Command : Erase Page
 */
static int mms_isc_erase_page(struct mms_ts_info *info, int offset)
{
	u8 write_buf[6] =ISC_CMD_ERASE_PAGE;

	struct i2c_msg msg[1] = {
		{
			.addr = info->client->addr,
			.flags = 0,
			.buf = write_buf,
			.len = 6,
		},
	};

	tsp_debug_dbg(true, &info->client->dev, "%s [START]\n", __func__);

	write_buf[4] = (u8)(((offset)>>8) & 0xFF);
	write_buf[5] = (u8)(((offset)>>0) & 0xFF);
	if (i2c_transfer(info->client->adapter, msg, ARRAY_SIZE(msg)) != ARRAY_SIZE(msg)) {
		tsp_debug_err(true, &info->client->dev, "%s [ERROR] i2c_transfer\n", __func__);
		goto ERROR;
	}

	if (mms_isc_read_status(info) != 0) {
		goto ERROR;
	}

	tsp_debug_dbg(true, &info->client->dev, "%s [DONE] - Offset [0x%04X]\n", __func__, offset);

	return 0;

ERROR:
	return -1;
}

/**
 * Command : Read Page
 */
static int mms_isc_read_page(struct mms_ts_info *info, int offset, u8 *data)
{
	u8 write_buf[6] =ISC_CMD_READ_PAGE;

	struct i2c_msg msg[2] = {
		{
			.addr = info->client->addr,
			.flags = 0,
			.buf = write_buf,
			.len = 6,
		}, {
			.addr = info->client->addr,
			.flags = I2C_M_RD,
			.buf = data,
			.len = ISC_PAGE_SIZE,
		},
	};

	tsp_debug_dbg(true, &info->client->dev, "%s [START]\n", __func__);

	write_buf[4] = (u8)(((offset)>>8) & 0xFF);
	write_buf[5] = (u8)(((offset)>>0) & 0xFF);
	if (i2c_transfer(info->client->adapter, msg, ARRAY_SIZE(msg)) != ARRAY_SIZE(msg)) {
		tsp_debug_err(true, &info->client->dev, "%s [ERROR] i2c_transfer\n", __func__);
		goto ERROR;
	}

	tsp_debug_dbg(true, &info->client->dev, "%s [DONE] - Offset [0x%04X]\n", __func__, offset);

	return 0;

ERROR:
	return -1;
}

/**
 * Command : Program Page
 */
static int mms_isc_program_page(struct mms_ts_info *info, int offset,
				const u8 *data, int length)
{
	u8 write_buf[134] = ISC_CMD_PROGRAM_PAGE;

	tsp_debug_dbg(true, &info->client->dev, "%s [START]\n", __func__);

	if (length > 128) {
		tsp_debug_err(true, &info->client->dev, "%s [ERROR] page length overflow\n", __func__);
		goto ERROR;
	}

	write_buf[4] = (u8)(((offset)>>8) & 0xFF);
	write_buf[5] = (u8)(((offset)>>0) & 0xFF);

	memcpy(&write_buf[6], data, length);

	if (i2c_master_send(info->client, write_buf, length+6 )!=length+6) {
		tsp_debug_err(true, &info->client->dev, "%s [ERROR] i2c_master_send\n", __func__);
		goto ERROR;
	}

	if (mms_isc_read_status(info) != 0) {
		goto ERROR;
	}

	tsp_debug_dbg(true, &info->client->dev, "%s [DONE] - Offset[0x%04X] Length[%d]\n",
		__func__, offset, length);

	return 0;

ERROR:
	return -1;
}

/**
 * Command : Exit ISC
 */
static int mms_isc_exit(struct mms_ts_info *info)
{
	u8 write_buf[6] = ISC_CMD_EXIT;

	tsp_debug_dbg(true, &info->client->dev, "%s [START]\n", __func__);

	if (i2c_master_send(info->client, write_buf, 6) != 6) {
		tsp_debug_err(true, &info->client->dev, "%s [ERROR] i2c_master_send\n", __func__);
		goto ERROR;
	}

	tsp_debug_dbg(true, &info->client->dev, "%s [DONE]\n", __func__);

	return 0;

ERROR:
	return -1;
}

/**
 * Flash chip firmware (main function)
 */
int mms_flash_fw(struct mms_ts_info *info, const u8 *fw_data,
				size_t fw_size, bool force, bool section)
{

	const struct mms_bin_hdr *fw_hdr;
	const struct mms_fw_img *img;
	struct i2c_client *client = info->client;
	int i;
	int retires = 3;
	int nRet;
	int nOffset;
	size_t size;
	size_t header_size;
	u8 *data;
	u8 *cpydata;

	bool update_flag = false;
	bool update_flags[MMS_FW_MAX_SECT_NUM] = {false, };

	u16 ver_chip[MMS_FW_MAX_SECT_NUM];
	u16 ver_file[MMS_FW_MAX_SECT_NUM];

	int offsetStart = 0;
	tsp_debug_dbg(true, &client->dev, "%s [START]\n", __func__);

	if (fw_size < sizeof(*fw_hdr) || !fw_data)
		goto invalid_fw;

	fw_hdr = (const struct mms_bin_hdr *)fw_data;
	if (!fw_hdr->section_num || fw_hdr->section_num > MMS_FW_MAX_SECT_NUM ||
	    memcmp(CHIP_FW_CODE, &fw_hdr->tag[4], 4))
		goto invalid_fw;

	header_size = sizeof(*fw_hdr) + fw_hdr->section_num * sizeof(*img);
	if (fw_hdr->binary_offset < header_size ||
	    fw_hdr->binary_offset > fw_size ||
	    !fw_hdr->binary_length || fw_hdr->binary_length > ISC_MAX_FW_SIZE ||
	    fw_hdr->binary_length > fw_size - fw_hdr->binary_offset)
		goto invalid_fw;

	size = ALIGN(fw_hdr->binary_length, ISC_PAGE_SIZE);
	img = (const struct mms_fw_img *)(fw_data + sizeof(*fw_hdr));
	for (i = 0; i < fw_hdr->section_num; i++) {
		if (img[i].offset > fw_hdr->binary_length ||
		    img[i].length > fw_hdr->binary_length - img[i].offset ||
		    img[i].start_page > img[i].end_page ||
		    img[i].start_page * MMS_FW_SECTION_PAGE_SIZE >= size ||
		    img[i].end_page > DIV_ROUND_UP(size, MMS_FW_SECTION_PAGE_SIZE))
			goto invalid_fw;
	}

	//Check chip firmware version
	while (retires--) {
		if (!mms_get_fw_version_u16(info, ver_chip))
			break;
		nRet = mms_reboot(info);
		if (nRet)
			goto EXIT;
	}

	if (retires < 0) {
		tsp_debug_err(true, &client->dev,
			"%s [ERROR] cannot read chip firmware version\n",__func__);

		/* Automatic updates require a readable installed version. */
		if (info->init && !force) {
			nRet = -EIO;
			goto EXIT;
		}

		memset(ver_chip, 0xFFFF, sizeof(ver_chip));
		tsp_debug_dbg(true, &client->dev,
			"%s - Chip firmware version is set to [0xFFFF]\n", __func__);
	} else {
		tsp_debug_info(true, &client->dev,
			"%s - Chip firmware version [0x%04X 0x%04X 0x%04X 0x%04X]\n",
			__func__, ver_chip[0], ver_chip[1], ver_chip[2], ver_chip[3]);
	}

	//Set update flag
	tsp_debug_info(true, &client->dev,
		"%s - Firmware file info : Sections[%d] Offset[0x%08X] Length[0x%08X]\n",
		__func__, fw_hdr->section_num, fw_hdr->binary_offset, fw_hdr->binary_length);

	for (i = 0; i < fw_hdr->section_num; i++) {
		ver_file[i] = img[i].version;

		tsp_debug_dbg(true, &client->dev,
			"%s - Section info : Section[%d] Version[0x%04X] StartPage[%d]"
			" EndPage[%d] Offset[0x%08X] Length[0x%08X]\n",
			__func__, i, img[i].version, img[i].start_page,
			img[i].end_page,img[i].offset, img[i].length);

		tsp_debug_err(true, &client->dev,
			"%s - Section[%d] IC: %04X / BIN: %04X\n",
			__func__, i, ver_chip[i], ver_file[i]);

		//Compare section version
		if (ver_chip[i] < ver_file[i] || ver_chip[i] > ver_file[i] + 0x20) {
			//Set update flag
			update_flag = true;
			update_flags[i] = true;

			tsp_debug_info(true, &client->dev,
				"%s - Section[%d] is need to be updated.", __func__, i);
		}
	}

	//Set force update flag
	if (force == true) {
		update_flag = true;
		for (i = 0; i < fw_hdr->section_num; i++)
			update_flags[i] = true;

		tsp_debug_info(true, &client->dev, "%s - Force update\n", __func__);
	}

	if(info->dtdata->fw_update_skip)
		update_flag = false;

	//Exit when up-to-date
	if (update_flag == false) {
		nRet = fw_err_uptodate;
		tsp_debug_dbg(true, &client->dev,
			"%s [DONE] Chip firmware is already up-to-date\n", __func__);
		goto EXIT;
	}

	if (section) {
		for (i = 0; i < fw_hdr->section_num; i++) {
			if (update_flags[i]) {
				offsetStart = img[i].start_page * MMS_FW_SECTION_PAGE_SIZE;
				break;
			}
		}
	}

	data = vmalloc(size);
	if (!data)
		return -ENOMEM;

	cpydata = vzalloc(ISC_PAGE_SIZE);
	if (!cpydata) {
		nRet = -ENOMEM;
		goto err_alloc_cpydata;
	}

	memcpy(data, fw_data + fw_hdr->binary_offset, fw_hdr->binary_length);
	if (size > fw_hdr->binary_length)
		memset(data + fw_hdr->binary_length, 0xff,
		       size - fw_hdr->binary_length);
	nOffset = size - ISC_PAGE_SIZE;

	info->fw_erase_attempted = true;

	//Erase first page
	tsp_debug_info(true, &client->dev, "%s - Erase first page : Offset[0x%04X]\n",
				__func__, offsetStart);
	retires = 3;
	while (retires--) {
		nRet = mms_isc_erase_page(info, offsetStart);
		if (!nRet || (info->init && !force))
			break;
	}
	if (nRet) {
		tsp_debug_err(true, &client->dev, "%s [ERROR] clear first page failed\n", __func__);
		goto ERROR;
	}

	//Flash firmware
	tsp_debug_info(true, &client->dev, "%s - Start Download : Offset Start[0x%04X] End[0x%04X]\n",
				__func__, nOffset, offsetStart);
	while( nOffset >= offsetStart )
	{
		tsp_debug_dbg(true, &client->dev, "%s - Downloading : Offset[0x%04X]\n", __func__, nOffset);

		//Program (erase and write) a page
		nRet = mms_isc_program_page(info, nOffset, &data[nOffset], ISC_PAGE_SIZE);
		if (nRet != 0) {
			tsp_debug_err(true, &client->dev, "%s [ERROR] isc_program_page\n", __func__);
			goto ERROR;
		}

		//Verify (read and compare)
		nRet = mms_isc_read_page(info, nOffset, cpydata);
		if (nRet) {
			tsp_debug_err(true, &client->dev, "%s [ERROR] mms_isc_read_page\n", __func__);
			goto ERROR;
		}

		if (memcmp(&data[nOffset], cpydata, ISC_PAGE_SIZE)) {
#if MMS_FW_UPDATE_DEBUG
			print_hex_dump(KERN_ERR, "Firmware Page Write : ",
				DUMP_PREFIX_OFFSET, 16, 1, data, ISC_PAGE_SIZE, false);
			print_hex_dump(KERN_ERR, "Firmware Page Read : ",
				DUMP_PREFIX_OFFSET, 16, 1, cpydata, ISC_PAGE_SIZE, false);
#endif
			tsp_debug_err(true, &client->dev, "%s [ERROR] verify page failed\n", __func__);

			nRet = -1;
			goto ERROR;
		}

		nOffset -= ISC_PAGE_SIZE;
	}

	//Exit ISC
	nRet = mms_isc_exit(info);
	if (nRet != 0) {
		tsp_debug_err(true, &client->dev, "%s [ERROR] mms_isc_exit\n", __func__);
		goto ERROR;
	}

	//Reboot chip
	nRet = mms_reboot(info);
	if (nRet)
		goto ERROR;

	//Check chip firmware version
	if (mms_get_fw_version_u16(info, ver_chip)) {
		tsp_debug_err(true, &client->dev,
			"%s [ERROR] cannot read chip firmware version after flash\n", __func__);

		nRet = -1;
		goto ERROR;
	} else {
		for (i = 0; i < fw_hdr->section_num; i++) {
			if (ver_chip[i] != ver_file[i]) {
				tsp_debug_err(true, &client->dev,
					"%s [ERROR] version mismatch after flash."
					" Section[%d] : Chip[0x%04X] != File[0x%04X]\n",
					__func__, i, ver_chip[i], ver_file[i]);

				nRet = -1;
				goto ERROR;
			}
		}
	}

	nRet = 0;
	tsp_debug_dbg(true, &client->dev, "%s [DONE]\n", __func__);
	goto DONE;

ERROR:
	tsp_debug_err(true, &client->dev, "%s [ERROR]\n", __func__);
DONE:
	vfree(cpydata);
err_alloc_cpydata:
	vfree(data);
EXIT:
	return nRet;

invalid_fw:
	dev_err(&client->dev, "Invalid touchscreen firmware layout\n");
	return fw_err_file_type;
}
