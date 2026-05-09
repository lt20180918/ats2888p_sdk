#include "../tool_app_inner.h"
#include "tool_bt_backend.h"
#include <media_player.h>
#include <bt_manager.h>
#include <partition.h>
#include <flash.h>
#include <nvram_config.h>


void dae_tool_set_multi_link(void)
{

	if(bt_manager_get_dev_success_connected_num() < 2){
		struct app_msg msg = {0};
		msg.type = MSG_INPUT_EVENT;
		msg.cmd = MSG_ENTER_PAIRING_MODE;
		send_async_msg(APP_ID_MAIN, &msg);
	}
}

int dae_tool_get_audio_effect_input_sample_rate(int * sample_rate)
{

	void *dump_player = media_player_get_current_dumpable_player();
	if(!dump_player)
	{
		SYS_LOG_ERR("player is not setup");
		return -1;
	}

	if(sample_rate)
	{
		return media_player_get_effect_input_sample_rate(dump_player, sample_rate);
	}

	return -2;
}

int dae_tool_get_storge_start_addr(const struct partition_entry * part, int eq_id, int sample_rate)
{
	u16_t sample_rate_table[]={48000,44100,16000,8000};
	u8_t id = 0;
	u8_t sum = ARRAY_SIZE(sample_rate_table);

	for(id = 0; id < sum; id++)
	{
		if(sample_rate == sample_rate_table[id])
		{
			break;
		}
	}

	if(id >= sum)
	{
		SYS_LOG_ERR("sample_rate err");
		return -1;
	}

	int start_offset = (id + eq_id * sum) * MALLEUS_DAE_PARAM_SIZE;

	if(start_offset > part->size)
	{
		SYS_LOG_ERR("larger than part size 0x%x 0x%x",start_offset,part->size);
		return -1;
	}

	int start_addr = part->offset + start_offset;

	int ret =  ROUND_UP(start_addr, 4096);

	SYS_LOG_INF("start_addr 0x%x, ret 0x%x", start_addr, ret);

	return ret;

}



int dae_tool_write_flash(const struct partition_entry * dae_file_part, int addr, char* buff, int lenth)
{
	struct device *dev = NULL;

	if(!dae_file_part){
		SYS_LOG_ERR("partition err");
		return -EIO;
	}

	if(dae_file_part->storage_id == 1){
		dev = device_get_binding(CONFIG_XSPI1_NOR_ACTS_DEV_NAME);
	}else if (dae_file_part->storage_id == 0){
		dev = device_get_binding(CONFIG_XSPI_NOR_ACTS_DEV_NAME);
	}

	if(dev == NULL){
		SYS_LOG_ERR("storage_id open err %d", dae_file_part->storage_id );
		return -1;
	}

	int partition_start = dae_file_part->offset;
	int partition_end = dae_file_part->offset + dae_file_part->size;
	int erase_end = addr + lenth;


	if( addr < partition_start || addr > partition_end || erase_end  > partition_end || erase_end < partition_start)
	{
		printk("[%s] addr err, erase [%x,%x],partition[%x,%x]\n",__func__,addr,erase_end,partition_start,partition_end);
		return -2;
	}

	int ret = flash_erase(dev, addr, lenth);

	printk("[%s] ret %d. erase [%x,%x],partition[%x,%x]\n",__func__, ret, addr,erase_end,partition_start,partition_end);

	ret =  flash_write(dev, addr, buff, lenth);

	os_sleep(1);

	if(ret == 0)
	{
		char data[32] = {0};
		ret = flash_read(dev, addr, data, 32);

		print_buffer((void*)data, 1, 32, 16, 0);

		printk("[%s] ret %d \n",__func__, ret);
	}
	return ret;
}
//拼接成一个“e0_44”
//名字、地址、长度
typedef struct dae_data_info {
    char name[8];
    int phy_addr;
    int len;
    u32_t crc;
} dae_data_info_t;


int tool_save_dae_data_info(int eq_id, int sample_rate, int phy_addr, char* buf, int buf_len)
{
    dae_data_info_t dae_info;

    memset(&dae_info, 0, sizeof(dae_data_info_t));

    snprintf(dae_info.name, sizeof(dae_info.name), "e%d_%d", eq_id, sample_rate/1000);
    dae_info.len = buf_len;
    dae_info.phy_addr = phy_addr;

    dae_info.crc = utils_crc32(eq_id, buf, buf_len);

    SYS_LOG_INF("crc %d", dae_info.crc);

    nvram_config_set(dae_info.name, &dae_info, sizeof(dae_data_info_t));


    return 0;
}

int tool_get_dae_data_info(dae_data_info_t * info, int eq_id, int sample_rate)
{
    int ret = 0;
    char name[10];
    if(!info){
        SYS_LOG_ERR("param err");
        ret = -1;
        goto out;
    }

    memset(name, 0, sizeof(name));

    snprintf(name, sizeof(name), "e%d_%d", eq_id, sample_rate/1000);

    SYS_LOG_INF("name %s", name);

    ret = nvram_config_get(name, info, sizeof(dae_data_info_t));

    if(ret == sizeof(dae_data_info_t)){
        return 0;
    }

    SYS_LOG_INF("name %s, addr 0x%x, len %d, crc %d", info->name, info->phy_addr, info->len, info->crc);

out:
    return ret;
}

int dae_get_user_effect_by_eq_id(int eq_id, int sample_rate, char *buf, int buf_len)
{
    dae_data_info_t  info;
    int crc = 0;

    int ret = tool_get_dae_data_info(&info, eq_id, sample_rate);

    if(ret){
        SYS_LOG_ERR("err %d", ret);
        return -1;
    }

    if(info.len > buf_len){
        SYS_LOG_ERR("buf size is not enough");
        return -2;
    }



	const struct partition_entry * dae_file_part = partition_get_dae_file_part();
    struct device * dev = NULL;
	if(!dae_file_part){
		SYS_LOG_ERR("not found partition");
		return -1;
	}

	if(dae_file_part->storage_id == 1){
		dev = device_get_binding(CONFIG_XSPI1_NOR_ACTS_DEV_NAME);
	}else if (dae_file_part->storage_id == 0){
		dev = device_get_binding(CONFIG_XSPI_NOR_ACTS_DEV_NAME);
	}

	if(dev == NULL){
		SYS_LOG_ERR("storage_id open err %d", dae_file_part->storage_id );
		return -1;
	}

#if 0
    flash_read(dev, info.phy_addr, dae_data, info.len);
    print_buffer((void*)dae_data, 1, 32, 16, 0);
    crc = utils_crc32(eq_id, dae_data, buf_len);

    //void* cpu_tmp_ptr = soc_memctrl_create_temp_mapping(info.phy_addr, 0);
    //memcpy(dae_data, (char*)cpu_tmp_ptr, info.len);
    //soc_memctrl_clear_temp_mapping(cpu_tmp_ptr);
#endif


    flash_read(dev, info.phy_addr, buf, info.len);
    print_buffer((void*)buf, 1, 32, 16, 0);
    crc = utils_crc32(eq_id, buf, info.len);



    SYS_LOG_INF("crc %d", crc);

    if(crc != info.crc){
        SYS_LOG_ERR("crc err");
        return -3;
    }

    return info.len;
}

int dae_tool_burn_to_flash(int eq_id, int sample_rate, char *buffer_addr, int lenth )
{
	const struct partition_entry * dae_file_part = partition_get_dae_file_part();

	if(!dae_file_part){
		SYS_LOG_ERR("not found partition");
		return -1;
	}

	int storage_addr = dae_tool_get_storge_start_addr(dae_file_part, eq_id, sample_rate);
	if(storage_addr < 0){
		SYS_LOG_ERR("storage_addr err %d", storage_addr);
		return -2;
	}

	SYS_LOG_INF("eqid %d, storage_addr x%x, sample_rate %d\n",eq_id, storage_addr, sample_rate);

	int ret = dae_tool_write_flash(dae_file_part, storage_addr, buffer_addr, lenth);

    if( ! ret){
        tool_save_dae_data_info(eq_id, sample_rate, storage_addr, buffer_addr, lenth);
    }

	return 0;
}


