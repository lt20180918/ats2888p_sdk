#include <zephyr/sys/printk.h>
#include <zephyr/device.h>

#include "stub_hal.h"
#include <mem_manager.h>
#include <zephyr/logging/log.h>


/*tool_app_main在入口处调用，与PC工具类型无关*/
/*为struct stub_device分配空间，并绑定设备*/
/*调用open函数，实际调用到stub_hal2的usb_stub_init*/
struct stub_device* act_stub_open(char *dev_name)
{
    struct stub_device *stub;

    stub = (struct stub_device *)mem_malloc(sizeof(struct stub_device));
    if (NULL == stub)
    {
        return NULL;
    }

    memset((void *)stub, 0, sizeof(struct stub_device));

    stub->stub_dev = (struct device*)device_get_binding(dev_name);

    if (!stub->stub_dev)
    {
        mem_free(stub);
        return NULL;
    }

    stub_open(stub->stub_dev);
    stub->open_flag = 1;

    return stub;
}

int act_stub_close(struct stub_device** stub)
{
	if(!(*stub) || (*stub)->open_flag == 0){
		printk("NULL stub_dev\n");
		return -EINVAL;
	}

	stub_close((*stub)->stub_dev);
	(*stub)->open_flag = 0;
	mem_free(*stub);
	*stub = NULL;

	printk("usb_stub exited\n");

	return 0;
}

int stub_mod_cmd(struct stub_device* stub, void *param0, void *param1, void *param2, int cmd)
{
    if (stub->open_flag != 1)
    {
        return -1;
    }

    switch (cmd)
    {
	    case STUB_OP_CLOSE:
	    {
	    	/*调用到stub_hal2的usb_stub_exit*/
	        stub_close(stub->stub_dev);
	        mem_free(stub);

	        return 0;
	    }
	    case STUB_OP_IOCTL:
		{
			/*无功能*/
	        return stub_ioctl(stub->stub_dev, (u32_t)param0, param1, param2);
    	}

	    case STUB_OP_READ:
		{
			/*receive data from HOST*/
	        return stub_read(stub->stub_dev, (u32_t)param0, param1, (u32_t)param2);
    	}
		
	    case STUB_OP_WRITE:
		{
			/*send data to HOST*/
	        return stub_write(stub->stub_dev, (u32_t)param0, param1, (u32_t)param2);
    	}

	    case STUB_OP_EXT_RW:
		{
			/*收或发cmd，顺带算个校验和*/
	        return stub_ext_rw(stub->stub_dev, (stub_ext_param_t *)param0, (u32_t)param1);
    	}

	    case STUB_OP_RAW_RW:
    	{
    		/*无功能*/
	        return stub_raw_rw(stub->stub_dev, (u8_t *)param0, (u32_t)param1, (u32_t)param2);
    	}
		default:
		{
			printk("stub_mod_cmd: invalid cmd (%d)\n", cmd);
		}
    }

    return -1;
}
