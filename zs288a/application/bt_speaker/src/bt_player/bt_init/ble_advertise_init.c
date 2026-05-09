/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file system ble advertise
 */

#include <bt_manager.h>
#include <thread_timer.h>
#include "list.h"
#include <ctype.h>
#include <mem_manager.h>
#include <bt_manager_ble.h>
#include <stdlib.h>
#include <property_manager.h>
#include <bt_player.h>

#define GFP_BLE_ADV_POWER (-19)


#ifdef CONFIG_GFP_PROFILE
#define ADV_INTERVAL_MS (50)
#else
#define ADV_INTERVAL_MS (200) //(150)
#endif

#define TWS_WAIT_TIME_MS (2000)
#define TWS_SLAVE_WAIT_TIME_MS (TWS_WAIT_TIME_MS)
#define TWS_MASTER_WAIT_TIME_MS (TWS_WAIT_TIME_MS/3)
#define TWS_MASTER_WAIT_TIME1_MS (2500)

int print_hex_comm(const char* prefix, const void* data, unsigned int size);



typedef enum{
	ADV_TYPE_OTA = 0,
	ADV_TYPE_GFP,   //google fast pair
	ADV_TYPE_LEAUDIO,
	ADV_TYPE_MAX,
	ADV_TYPE_NONE,
}btmgr_adv_type_e;


typedef struct {
	uint8_t adv_enabled;
	uint8_t advert_state;
	uint8_t cur_adv_cnt;
	uint8_t total_adv_cnt;
	/*return status: btmgr_adv_state_e*/
	int (*adv_get_state)(void);
	int (*adv_enable)(void);
	int (*adv_disable)(void);
} btmgr_adv_register_func_t;

typedef struct
{
    struct list_head  node;
    char  var_id;
    u8_t  used;
    u8_t  size;
    u8_t  data[1];
} ble_adv_var_t;

typedef struct 
{
    uint8_t len;
    uint8_t type;
    uint8_t data[29];
}adv_data_t;

struct ble_adv_mngr
{
    u8_t inited;
    u8_t enabled;
    u8_t wait_reconn_phone;
    u8_t advert_state;
    u8_t adv_enabled;
    u8_t adv_index;
   	u8_t wait_tws_paired;
   	u8_t tws_role;
    u8_t total_time_cnt;
    u8_t curr_time_cnt;
   	u32_t begin_wait_time;

    struct thread_timer check_adv_timer;
    struct thread_timer update_timer;
    struct list_head  var_list;
    btmgr_adv_register_func_t* adv[ADV_TYPE_MAX];
};

static struct ble_adv_mngr  ble_adv_info;

static uint8_t _sys_ble_set_adv_data(adv_data_t *adv_data)
{
    uint8_t ad_buf[31], sd_buf[31];
    int ad_len, sd_len,i;
    adv_data_t *t;
    uint8_t ret = 0;

    ad_len = sd_len = 0;

    for(i = 0; i < 4;i++)
    {
        t = &adv_data[i];
        if (t->len > 0 && 0 == sd_len &&
            ad_len + t->len + 1 <= sizeof(ad_buf) )
        {
        	memcpy(&ad_buf[ad_len], t, t->len + 1);
			    ad_len += t->len + 1;
            t->len = 0;
        }
        else if (t->len > 0 && 
            sd_len + t->len + 1 <= sizeof(sd_buf) )
        {
        	memcpy(&sd_buf[sd_len], t, t->len + 1);
			    sd_len += t->len + 1;
            t->len = 0;
        }
    }

    if(ad_len > 0 || sd_len > 0)
    {
        //SYS_LOG_INF("### set adv data: ad_len=%d, sd_len=%d\n", ad_len, sd_len);
//        print_hex_comm("### ad_data: ", ad_buf, ad_len);
//        print_hex_comm("### sd_data: ", sd_buf, sd_len);
        /* set ble advertise ad & sd data */
        bt_manager_ble_set_adv_data(ad_buf, ad_len, sd_buf, sd_len);
        
        ret = 1;
    }  	
	  return ret;
}

static int _ble_adv_get_variable(char var_id, void* data, int size)
{
    struct ble_adv_mngr *p = &ble_adv_info;
    ble_adv_var_t *var;

    //SYS_LOG_INF("### get id = '%c', data: %s", var_id, data);
    
    list_for_each_entry(var, &p->var_list, node)
    {
        if (var->var_id == var_id)
        {
            if (size > var->size)
            {
                size = var->size;
            }

            memcpy(data, var->data, size);
            //print_hex("data: ", data, size);

            /* 标记已使用该变量, 在重新设置变量时更新广播数据
             */
            var->used = 1;

            return size;
        }
    }

    //SYS_LOG_INF("### get null !!!\n");
    return 0;
}
/**/
int ble_get_hex(void* buf, int size, u8_t* str)
{
    u8_t*  p = buf;
    int    i = 0;
    int    j = 0;
    
    while (i < size && str[j] != '\0')
    {
        char  ch1 = str[j];
        char  ch2 = str[j+1];

        if (ch1 == '%')
        {
            i += _ble_adv_get_variable(ch2, &p[i], size - i);
            j += 2;
            
            continue;
        }
        
        if (isxdigit(ch1) &&
            isxdigit(ch2))
        {
            char  tmp_str[3];

            tmp_str[0] = ch1;
            tmp_str[1] = ch2;
            tmp_str[2] = '\0';

            p[i] = (u8_t)strtoul(tmp_str, NULL, 16);
            
            i += 1;
            j += 2;
        }
        else
        {
            j += 1;
        }
    }

    return i;
}

/**/
void sys_check_ble_adv_stop(void)
{
    struct ble_adv_mngr *p = &ble_adv_info;	

	  if (p->adv[p->adv_index] && p->adv[p->adv_index]->advert_state && p->adv[p->adv_index]->adv_disable)
    {	
       //adv disable
       if (p->adv_index != ADV_TYPE_LEAUDIO && p->adv_index < ADV_TYPE_MAX)
       {	
         p->adv[p->adv_index]->advert_state = false;
         p->adv[p->adv_index]->adv_disable();
         //SYS_LOG_INF("rrr:%d\n",p->adv_index);
       }
       else if ((p->adv_index == ADV_TYPE_LEAUDIO)&&((p->adv[p->adv_index]->adv_get_state()& ADV_STATE_BIT_ENABLE) == 0))
       {
       	 p->adv[p->adv_index]->advert_state = false;
         p->adv[p->adv_index]->adv_disable();
       }          	
    }
	
}

/* 检查打开或关闭 BLE 广播
 */
bool ble_adv_check_enable(void)
{
    struct ble_adv_mngr *p = &ble_adv_info;
    bool enable = true;

    if (!bt_manager_is_ready())
    {
        return false;
    }
    
    /* 可根据相关状态动态控制打开或关闭 BLE 广播
     */
    enable = p->adv_enabled;
    if(!enable)
    {
        enable = false;
        goto end;
    }

	/* PAWR TWS connected or In auracast , disable ble adv*/
    if (bt_manager_tws_pawr_is_connected() || btplayer_auracast_get_role() != BTPLAYER_AURACAST_ROLE_NONE){
        if (bt_manager_ble_is_connected()){
            bt_manager_ble_disconnect(NULL);
        }
        sys_check_ble_adv_stop();
        enable = false;
        goto end;
    }

	/* BLE 已连接关闭蓝牙 */
    if (bt_manager_ble_is_connected())
    {
       sys_check_ble_adv_stop();
       enable = false;
       goto end;	
    }

#ifdef CONFIG_GFP_PROFILE
    /*
      在pair mode模式下,gfp 的广播周期为ADV_INTERVAL_MS
      连续广播两次
      非pair mode模式下,gfp 的广播周期为ADV_INTERVAL_MS * 2
      每次连续广播一次
    */
    if (bt_manager_br_get_link_status()&BT_LINK_STATUS_PAIR_MODE)
    {
        p->total_time_cnt = 1;
        p->adv[ADV_TYPE_GFP]->total_adv_cnt = 2;
    }
    else
    {
        p->total_time_cnt = 2;
        p->adv[ADV_TYPE_GFP]->total_adv_cnt = 1;
    }
#endif    

end:
    
    return enable;
}


static void sys_ble_check_advertise(struct thread_timer *ttimer, void *expiry_fn_arg)
{   
    struct ble_adv_mngr *p = &ble_adv_info;
    uint8_t i = 0;
    bool tmp_need_check = false;
    static int8_t last_adv_index = -1;
    uint8_t adv_update_bit;

    if (!ble_adv_check_enable())
    {
        return;
    }
    p->curr_time_cnt++;
    if (p->curr_time_cnt < p->total_time_cnt)
    {
        return;
    } 
    else
    {
        p->curr_time_cnt = 0;
    }

adv_start_check:
    //SYS_LOG_INF("chh:%d %d %d\n",p->adv_index,p->adv[p->adv_index]->advert_state, last_adv_index);
    if ((p->adv[p->adv_index])&&(p->adv[p->adv_index]->adv_get_state() & ADV_STATE_BIT_ENABLE))
    {
       //SYS_LOG_INF(":%d %d %d\n",p->adv_index,p->adv[p->adv_index]->cur_adv_cnt,p->adv[p->adv_index]->total_adv_cnt);
       if (p->adv[p->adv_index]->cur_adv_cnt >= p->adv[p->adv_index]->total_adv_cnt)
       {
          p->adv[p->adv_index]->cur_adv_cnt = 0;
          p->adv_index++;
          tmp_need_check = true;
       }
    }
    else
    {
       
       p->adv_index++;
       //循环检查几次？
       if (p->adv_index >= ADV_TYPE_MAX)
       {
         p->adv_index = 0;
       }
       i++;
       if (i <= ADV_TYPE_MAX)
       {	
          goto adv_start_check;
       }
       else
       {
          return;	
       }	  	
    }	    
    if (p->adv_index >= ADV_TYPE_MAX)
    {
        p->adv_index = 0;
    }
    
    if (p->adv[p->adv_index] && p->adv[p->adv_index]->adv_enable && (p->adv[p->adv_index]->adv_get_state() & ADV_STATE_BIT_ENABLE))
    {
        adv_update_bit = p->adv[p->adv_index]->adv_get_state() & ADV_STATE_BIT_UPDATE;
        if (!adv_update_bit &&
            (last_adv_index >=0) &&
            (last_adv_index == p->adv_index) && 
            (p->adv[p->adv_index]->advert_state == true)){
            p->adv[p->adv_index]->cur_adv_cnt++;
            goto Exit;
        }

        if ((last_adv_index >=0)&& p->adv[last_adv_index] && p->adv[last_adv_index]->advert_state && p->adv[last_adv_index]->adv_disable)
        {	
            //adv disable
            p->adv[last_adv_index]->advert_state = false;
            p->adv[last_adv_index]->adv_disable();		
        }

        p->adv[p->adv_index]->adv_enable();
        p->adv[p->adv_index]->cur_adv_cnt++;
        p->adv[p->adv_index]->advert_state = true;

        last_adv_index = p->adv_index;
        //SYS_LOG_INF("cur_adv_cnt:%d %d \n",p->adv_index,p->adv[p->adv_index]->cur_adv_cnt);
    }
    else
    {   
        if (tmp_need_check)
        {
            goto adv_start_check;
        }
    }
Exit:
    return;
}





int sys_ble_adv_register(int adv_type, btmgr_adv_register_func_t* funcs)
{
  struct ble_adv_mngr *p = &ble_adv_info;
	
	SYS_LOG_INF("%d",adv_type);

	if (adv_type < ADV_TYPE_MAX){
		p->adv[adv_type] = funcs;
		if (funcs) {
			p->adv[adv_type]->adv_enabled = 1;
		}
	}

	return 0;
}

#ifdef CONFIG_GFP_PROFILE

static int gfp_ble_mgr_adv_state(void)
{
    struct ble_adv_mngr *p = &ble_adv_info;
    
    if (p->adv[ADV_TYPE_GFP] && (!(p->adv[ADV_TYPE_GFP]->adv_enabled)))
    {
       return 0;	
    }	

   if (bt_manager_ble_is_connected())
   {
       return 0;	
   }

   return (ADV_STATE_BIT_ENABLE | ADV_STATE_BIT_UPDATE);
}

static int gfp_ble_mgr_adv_enable(void)
{
    adv_data_t *adv_data;
    adv_data_t *t;
    int len;

    adv_data = mem_malloc(4 *sizeof(adv_data_t));
    if(adv_data == NULL)
    {
        SYS_LOG_ERR("malloc failed");
        goto end;
    }
    memset(adv_data, 0, 4 *sizeof(adv_data_t));
    
    /* flags*/
    t = &adv_data[0];
    t->type = 0x01;
    t->data[0] = (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR);
    t->len = 2;

    /* adv tx power*/
    t = &adv_data[1];
    t->type = 0x0A;
    t->data[0] = GFP_BLE_ADV_POWER;
    t->len = 2;

    /* gfp account adv*/
    t = &adv_data[2];
    len = bt_manager_gfp_account_data_get(&(t->data[0]));

//    SYS_LOG_INF("%s %d len %d.",__func__,__LINE__,len);
    if (len >= 2)
    {
        /* GFP Service Data
         */
        t->type = 0x16;
        t->len  = len + 1;
    }    
    if (_sys_ble_set_adv_data(adv_data))
    {    
        bt_manager_ble_set_adv_enable(true);
    }
    mem_free(adv_data);

end:
	return 0;
}

static int gfp_ble_mgr_adv_disable(void)
{
	bt_manager_ble_set_adv_enable(false);
	return 0;
}
#endif


static int ota_ble_mgr_adv_state(void)
{
    struct ble_adv_mngr *p = &ble_adv_info;
    
    if (p->adv[ADV_TYPE_OTA] && (!(p->adv[ADV_TYPE_OTA]->adv_enabled)))
    {
        return 0;
    }

    if(BTPLAYER_MODE_LE_AUDIO == btplayer_get_mode())
    {
        return 0;
    }

    if (bt_manager_tws_pawr_is_connected()){
        return 0;
    }

    if  (btplayer_auracast_get_role() != BTPLAYER_AURACAST_ROLE_NONE){
        return 0;
    }

    if (bt_manager_ble_is_connected())
    {
        return 0;	
    }

    return ADV_STATE_BIT_ENABLE;
}

static int ota_ble_mgr_adv_disable(void)
{
	bt_manager_ble_set_adv_enable(false);
	return 0;
}

static int ota_ble_mgr_adv_enable(void)
{
	adv_data_t *adv_data;
	adv_data_t *t;
	int name_len;

	adv_data = mem_malloc(4 *sizeof(adv_data_t));
	if(adv_data == NULL)
	{
		SYS_LOG_ERR("malloc failed");
		goto end;
	}
	memset(adv_data, 0, 4 *sizeof(adv_data_t));

	/* flags*/
	t = &adv_data[0];
	t->type = 0x01;
	t->data[0] = (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR);
	t->len = 2;

	/* BLE name */
	t = &adv_data[1];
	name_len = property_get(CFG_BLE_NAME, &t->data[0], 29);
	t->type = BT_DATA_NAME_COMPLETE;
	t->len  = strlen(&t->data[0]) + 1;
	//SYS_LOG_INF("%s %d name_len %d.",__func__,__LINE__,strlen(&t->data[0]));

	if (_sys_ble_set_adv_data(adv_data))
	{
		bt_manager_ble_set_adv_enable(true);
	}
	mem_free(adv_data);
end:
	return 0;
}

#ifdef CONFIG_GFP_PROFILE
static btmgr_adv_register_func_t gfp_ble_adv_funcs = {
	.adv_enabled = 0,
	.advert_state = 0,
	.cur_adv_cnt = 0,
	.total_adv_cnt = 2,
	.adv_get_state = gfp_ble_mgr_adv_state,
	.adv_enable = gfp_ble_mgr_adv_enable,
	.adv_disable = gfp_ble_mgr_adv_disable,
};
#endif

static btmgr_adv_register_func_t ota_ble_adv_funcs = {
	.adv_enabled = 0,
	.advert_state = 0,
	.cur_adv_cnt = 0,
	.total_adv_cnt = 1,
	.adv_get_state = ota_ble_mgr_adv_state,
	.adv_enable = ota_ble_mgr_adv_enable,
	.adv_disable = ota_ble_mgr_adv_disable,
};

#ifdef CONFIG_BT_LE_AUDIO
static btmgr_adv_register_func_t lea_adv_funcs = {
	.adv_enabled = 0,
	.advert_state = 0,
	.cur_adv_cnt = 0,
	.total_adv_cnt = 1,	
	.adv_get_state = bt_manager_umr_adv_state,
	.adv_enable = bt_manager_umr_start_adv,
	.adv_disable = bt_manager_umr_stop_adv,
};
#endif

int sys_ble_advertise_init(void)
{
    struct ble_adv_mngr *p = &ble_adv_info;

    memset(p, 0, sizeof(struct ble_adv_mngr));
    p->inited = 1;

    INIT_LIST_HEAD(&p->var_list);

#ifdef CONFIG_GFP_PROFILE
	bt_manager_gfp_init();
    sys_ble_adv_register(ADV_TYPE_GFP, (btmgr_adv_register_func_t*)&gfp_ble_adv_funcs);
#endif
    sys_ble_adv_register(ADV_TYPE_OTA, (btmgr_adv_register_func_t*)&ota_ble_adv_funcs);

#ifdef CONFIG_BT_LE_AUDIO
    sys_ble_adv_register(ADV_TYPE_LEAUDIO, (btmgr_adv_register_func_t*)&lea_adv_funcs);
#endif
    
    /* 启用 BLE 功能时默认允许广播
     */
    p->adv_enabled = 1;
    p->adv_index = 0;
    p->total_time_cnt = 1;
    
	SYS_LOG_INF("timer addr: %p, timer func addr: %p\n", &p->check_adv_timer, sys_ble_check_advertise);
	SYS_LOG_INF("current BTPLAYER tid addr: %p\n", _current);
    thread_timer_init(&p->check_adv_timer, sys_ble_check_advertise, NULL);
    thread_timer_start(&p->check_adv_timer, ADV_INTERVAL_MS, ADV_INTERVAL_MS);


    SYS_LOG_INF("### ble init %d %d\n",p->tws_role,p->wait_reconn_phone);
    return 0;
}

void sys_ble_advertise_deinit(void)
{
    struct ble_adv_mngr *p = &ble_adv_info;

    if (thread_timer_is_running(&p->check_adv_timer)) {
        thread_timer_stop(&p->check_adv_timer);
    }
    
    sys_ble_adv_register(ADV_TYPE_OTA, NULL);
    sys_ble_adv_register(ADV_TYPE_LEAUDIO, NULL);

#ifdef CONFIG_GFP_PROFILE
    sys_ble_adv_register(ADV_TYPE_GFP, NULL);
	bt_manager_gfp_deinit();
#endif

    SYS_LOG_INF("### ble deinit.\n");
}

