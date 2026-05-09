#ifndef __LIB_K1_ASRC_C_H__
#define __LIB_K1_ASRC_C_H__
/**
* @file lib_k1_asrc_drv.h 
* @brief k1_asrc_drv.lib provide asynchronous sampling rate conversion function   ,run at ck802
* @author jessica Bai
* @date 2025-07-29 
* @version version 1.0 
* @par Copyright (c): 2014-2024 Actions Technology Co., Ltd.
* @note
* ASRC feature: 
* 1. support 2 instances
* 2. support 1：24 upscale max
* 3. support 4:1 downscale max
* 4. outrate support 8000hz~192000hz
* 5. asrc_clk: 
*		outrate=[8000, 48000]hz, asrc_clk >=48M
*		outrate=(48000, 96000]hz, asrc_clk >=96M
*		outrate=(96000, 192000]hz, asrc_clk >=150M
*this run at DSPcore
* 		
*/ 

/**  device_idx */
#define  ASRC_DEVICE_0 0
#define  ASRC_DEVICE_1 1 

/**  type */
#define ASRC_TYPE_BITSTREAM  0
#define ASRC_TYPE_FRAMES  1

/**  mode */
#define ASRC_SSRC 	0
#define ASRC_SAMPS 	  1
#define ASRC_PHASE 	2
#define ASRC_BYPASS 3

/**  chs */
#define ASRC_CHS_MONO 1
#define ASRC_CHS_STEREO 2

/**  inconnect/outconnect */
#define ASRC_CONNECT_AUDIO 0
#define ASRC_CONNECT_DMA   1
#define ASRC_CONNECT_DSP   2
#define ASRC_CONNECT_DSPDMA 3
#define ASRC_CONNECT_MCU 4


/**  sclkin */
#define ASRC_IISRX0_BCLK 0
#define ASRC_IISRX1_BCLK 1 
#define ASRC_ADCCLK_BCLK 5
#define ASRC_SPDIFRX_BCLK 6

/**  sclkout */
#define ASRC_IISTX0_BCLK 0
#define ASRC_IISTX1_BCLK 1 
#define ASRC_DACCLK0_BCLK 5
#define ASRC_DACCLK1_BCLK 6
#define ASRC_SPDIFTX_BCLK 7


/**  ASRC_CMD_SET_TDM */
#define ASRC_TDM4 4 


/**  ASRC_CMD_SET_MULTILINE */
#define ASRC_MULTILINE1 1
#define ASRC_MULTILINE2 2 



/**  ASRC_CMD_SET_KERNEL */
#define  ASRC_RUN_DSP 0         
#define  ASRC_RUN_CPU 1        

/*ASRC_CMD_SET_DMAOUT_MODE. This item only needs to be configured when DMA BRST8 output is present*/
#define ASRC_DMAOUT_MODE_CIRCLE (0)
#define ASRC_DMAOUT_MODE_NORMAL (1)


/*ASRC_CMD_SET_DMAIN_TRANSFER_METHODS, ASRC_CMD_SET_DMAOUT_TRANSFER_METHODS*/
#define ASRC_DMA_TRANSFER_BRUST8 (0)
#define ASRC_DMA_TRANSFER_SINGLE (1)

 
/**  asasrc_init_t */ 
typedef struct
{
	unsigned int  device_idx;
	unsigned int  type; 
	unsigned int  mode; 
	unsigned int  inrate; 
	unsigned int  outrate;
	unsigned int  chs; 
	unsigned int  inconnect; 
	unsigned int  outconnect;
	unsigned int  sclkin; 
	unsigned int  sclkout; 
}asasrc_init_t;


/**  asasrc_update_decimratio */ 
typedef struct
{
	unsigned int  inrate;     ///< such as 8000
	unsigned int  outrate;    ///< such 44100
}asasrc_update_decimratio;


/**  asasrc_process_frames_t */ 
typedef struct
{
	unsigned int  insamps; 
}asasrc_process_frames_t;

/**  asasrc_ret_t */   
typedef enum 
{
	ASRC_RET_OK =0,
	ASRC_RET_FAILED=-1,
	ASRC_RET_PARAMS_ERROR=-2,
	ASRC_RET_DEVICE_ERROR=-3,	
}asasrc_ret_t;

/**  asasrc_phase_params_t */ 
typedef struct asasrc_phase_params_
{		
	int time_bit; 
	int phase_shift1;           
	int phase_shift2;           
	int phase_longtime_shift1;   
	int phase_longtime_shift2;      
}asasrc_phase_params_t; 

typedef struct asasrc_iis_to_daclrm_param_
{
	int iisclk_to_dacLR;	///<ASRC_IISRX0_BCLK or ASRC_IISRX1_BCLK
	int iisclk_to_dacM;		///<ASRC_IISRX0_BCLK or ASRC_IISRX1_BCLK
}asasrc_iis_to_daclrm_param_t;
/**  asasrc_ops_cmd_t */
typedef enum 
{	 
	ASRC_CMD_OPEN =0,		                ///< open	
	ASRC_CMD_CLOSE,		                    ///< close
	ASRC_CMD_INIT,		                    ///< init handle	
	ASRC_CMD_START,			                ///< start
	ASRC_CMD_STOP,			                ///< Stop the current running device 
	ASRC_CMD_SET_FADEIN,	                ///< fade-in mode 
	ASRC_CMD_SET_FADEOUT,	                ///< fade-out mode			
	ASRC_CMD_SET_KERNEL,	                ///< run platform, DSP/CPU
	ASRC_CMD_SET_TDM,		                ///< TDM4, OR TDM8
	ASRC_CMD_SET_MULTILINE,	                ///< MULTILINE 2/3/4
	ASRC_CMD_SET_INSAMPS,	                ///< set frame-length , ONLY USED BY FRAMES-TYPE
	ASRC_CMD_ENABLE_INTERRUPT,	            ///< not used
	ASRC_CMD_DISABLE_INTERRUPT,	            ///< not used
	ASRC_CMD_SET_DMAIN_BITDEPTH,            ///< input-bitwidth, only dma/dspdma transmission mode
	ASRC_CMD_SET_DMAOUT_BITDEPTH,           ///< output-bitwidth, only dma/dspdma transmission mode
	ASRC_CMD_SET_DMAOUT_MODE,               ///< dma-out mode, only dma/dspdma transmission mode& frame_type
	ASRC_CMD_PROCESS_FRAMES,                ///< frame-type :process one frame-indata	
	ASRC_CMD_PROCESS_FRAMES_WAIT_FINISHED,  ///< Waiting for one frame to finish running	
	ASRC_CMD_QUERY_OUTSAMPS,                ///< After one frame runs, query the output samples	
	ASRC_CMD_QUERY_OUTSAMPS_ACCUM,          ///< Accumulate query output samples
	ASRC_CMD_GET_OUTFIFO_STA,               ///< query asrc-out-fifo LEVEL
	ASRC_CMD_APS_SET_LEVEL,                 ///< Water level regulation level.Fixed point Q.25,such level=0.03%, set val should be  (int32)(0.03%*powe(2,25))	
	ASRC_CMD_APS_SET_GRADIENT_STEP,	        ///< level-step, range[0, 31]
	ASRC_CMD_PHASE_SET_TIMEUS,              ///< 	Virtual input clock signal,Unit microseconds
	ASRC_CMD_PHASE_SET_FRAMELEN,            ///< frame-length,  Unit 0.1 milliseconds*10 
	ASRC_CMD_PHASE_RECOVER_PARAMS,          ///< Restore to initial state
	ASRC_CMD_PHASE_QUERY_PARAMS,            ///< Query current  state	
	ASRC_CMD_FORECAST_OUTSAMPS,             ///< NOT USED! Predict the current frame's running result:  ASRC_SSRC int32， ASRC_PHASE/ASRC_SAMPS Q.16	  
	ASRC_CMD_OUTCLK_FROM_TDM4,              ///< special cmd: asrc_output_is_2ch data by dma, but sclk_out is from tdm4_clk
	ASRC_CMD_OUTCLK_FROM_TDM8,               ///< special cmd: asrc_output_is_2ch data by dma, but sclk_out is from tdm8_clk	
	ASRC_CMD_SET_I2S_TO_DACLRM ,              ///< special cmd: I2SRx(i)+I2SRx(j)->dac0(LR)&dac1(M)(dacLRM 3channel) 
	
		
	/*dma in transfer method*/
	ASRC_CMD_SET_DMAIN_TRANSFER_METHODS,
	/*dma out transfer method*/
	ASRC_CMD_SET_DMAOUT_TRANSFER_METHODS,
}asasrc_ops_cmd_t;

/** 
* Discription asrc_cmd_ops
* @param[in]  hnd    handle
* @param[in]  cmd    command word
* @param[in]  args   Command word parameters
* @return     asasrc_ret_t
* @ref         
* @see   
* @note  
*/
asasrc_ret_t asrc_cmd_ops(void* hnd, asasrc_ops_cmd_t cmd, unsigned int args);

 
/** 
* Discription mcu_dsp_write_to_AsrcInFifo
* @param[in]  idx           device_idx
* @param[in]  input_addr    source address
* @param[in]  write_count   write sample count
* @return     void
* @ref         
* @see   
* @note  
*/
void mcu_dsp_write_to_AsrcInFifo(unsigned int idx ,unsigned int input_addr, unsigned int write_count);


/** 
* Discription mcu_dsp_read_from_asrcOutFifo
* @param[in]  idx           device_idx
* @param[in]  output_addr   dest address
* @param[in]  write_count   read sample count
* @return     void
* @ref         
* @see   
* @note  
*/
void mcu_dsp_read_from_asrcOutFifo(unsigned int idx, unsigned int output_addr, unsigned int read_count);
#endif
