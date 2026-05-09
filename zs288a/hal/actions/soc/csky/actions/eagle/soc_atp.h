/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef	_ACTIONS_SOC_ATP_H_
#define	_ACTIONS_SOC_ATP_H_

#ifndef _ASMLANGUAGE

/**
 * @brief atp get rf calib function
 *
 * This function is used to obtain RF calibration parameters
 *
 * @param id 0: get power table version bit
 *           1: get power index
 *           2: get avdd_if adjust param
 *          other value: invalid
 *
 * @param calib_val: return calib value
 * @return 0 if invoked succsess.
 * @return -1 if invoked failed.
 */
extern int soc_atp_get_rf_calib(int id, unsigned int *calib_val);

/**
 * @brief atp get pmu calib function
 *
 * This function is used to obtain pmu calibration parameters
 *
 * @param id 0: get adc1 offset param
 *           1: get adc2 offset param
 *           2: get adc1 gain param
 *           3: get adc2 gain param
 *           4: get dc5vadc param
 *           5: get batadc param
 *           6: get vd12 param
 *           7: get sensoradc param
 *           8: get vccadc param
 *          other value:invalid
 * @param calib_val: return calib value
 * @return 0 if invoked succsess.
 * @return -1 if invoked failed.
 */
extern int soc_atp_get_pmu_calib(int id, unsigned int *calib_val);

/**
 * @brief atp get hosc calib function
 *
 * This function is used to obtain hosc calibration parameters
 *
 * @param id 0: get array0 param
 *           1: get array1 param
 *          other value:invalid
 * @param calib_val: return calib value
 * @return 0 if invoked succsess.
 * @return -1 if invoked failed.
 */
extern int soc_atp_get_hosc_calib(int id, unsigned int *calib_val);

/**
 * @brief atp get fcc param
 *
 * This function is used to obtain fcc parameters
 *
 * @param id 0: get array0 param
 *           1: get array1 param
 *          other value:invalid
 * @param param_val: return param value
 * @return 0 if invoked succsess.
 * @return -1 if invoked failed.
 */
//extern int soc_atp_get_fcc_param(int id, unsigned int *param_val);


/**
 * @brief atp get soc package info
 *
 * This function is used to obtain soc package info
 *
 * @param param_val: return param value
 * 1: ATS2888; 10: ATS2887; 1000: ATS2935; 0xf: reserved
 * @return 0 if invoked succsess.
 * @return -1 if invoked failed.
 */
extern int soc_atp_get_package_info(unsigned int *param_val);

/**
 * @brief atp get soc uuid
 *
 * This function is used to obtain soc uuid
 *
 * @param uuid_low/uuid_high: return param value, total 64bits
 * @return 0 if invoked succsess.
 * @return -1 if invoked failed.
 */
extern int soc_atp_get_uuid(unsigned int *uuid_low, unsigned int *uuid_high);

/**
 * @brief atp get audio calib function
 *
 * This function is used to obtain audio calibration parameters
 *
 * @param id 0: get dac_L channel offset
 *           1: get dac_R channel offset
 *			 2: get dac_M channel offset
 *			 3: get dac_FT_flag
 *          other value:invalid
 * @param calib_val: return calib value
 * @return 0 if invoked succsess.
 * @return -1 if invoked failed.
 */
extern int soc_atp_get_audio_calib(int id, unsigned int *calib_val);

#endif /* _ASMLANGUAGE */

#endif /* _ACTIONS_SOC_ATP_H_	*/
