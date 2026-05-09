
#ifndef ZEPHYR_DRIVERS_PWM_CONTEXT_H_
#define ZEPHYR_DRIVERS_PWM_CONTEXT_H_
/* pwm reg list */
#define PWM_FIFO(base)                (0xa00 + base)
#define PWM_IR(base)                  (0xb00 + base)
#define PWM_INT_CTL(base)             (0xc00 + base)
#define PWM_PENDING(base)             (0xc04 + base)
#define PWM_BREATH(base)              (0x50 + base)
#define PWM_BREATH_REG_SIZE           (0x20)

/* pwm control registers */

/* group 1~4 breath mode reg */
struct acts_pwm_breath_mode {
	volatile u32_t pwm_bth_a;
	volatile u32_t pwm_bth_b;
	volatile u32_t pwm_bth_c;
	volatile u32_t pwm_bth_d;
	volatile u32_t pwm_bth_e;
	volatile u32_t pwm_bth_f;
	volatile u32_t pwm_bth_hl;
	volatile u32_t pwm_bth_st;
};

/* group 0~5 */
struct acts_pwm_groupx {
	volatile u32_t ctrl0;
	volatile u32_t ctrl1;
	volatile u32_t ch_ctrl0;
	volatile u32_t ch_ctrl1;
	volatile u32_t ch_ctrl2;
	volatile u32_t repeat;
	volatile u32_t cntmax;
	volatile u32_t cmp[10];
};

/* fifo */
struct acts_pwm_fifo {
	volatile u32_t fifoctl;
	volatile u32_t fifodat;
	volatile u32_t fifosta;
};

/* IR */
struct pwm_ir_mode_param_t {
	u32_t ir_period;
	u32_t ir_duty;
	u32_t ir_lc;
	u32_t ir_pl0_pre;
	u32_t ir_pl0_post;
	u32_t ir_pl1_pre;
	u32_t ir_pl1_post;
	u32_t ir_ll;
	u32_t ir_ld;
	u32_t ir_pl;
	u32_t ir_pd0;
	u32_t ir_pd1;
	u32_t ir_sl;
	u32_t ir_asc;
	u32_t buf_num;
	u16_t mode;
	u32_t ir_Tf;
	u8_t ir_stop_bit;

};

struct acts_pwm_ir {
	volatile u32_t ir_period;
	volatile u32_t ir_duty;
	volatile u32_t ir_lc;
	volatile u32_t ir_pl0_pre;
	volatile u32_t ir_pl0_post;
	volatile u32_t ir_pl1_pre;
	volatile u32_t ir_pl1_post;
	volatile u32_t ir_ll;
	volatile u32_t ir_ld;
	volatile u32_t ir_pl;
	volatile u32_t ir_pd0;
	volatile u32_t ir_pd1;
	volatile u32_t reserve[2];
	volatile u32_t ir_sl;
	volatile u32_t ir_asc;
	volatile u32_t ir_ctl;
};

#define PWM_DATA_BITW_8                      (8)
#define PWM_DATA_BITW_16                     (16)
#define PWM_DATA_BITW_24                     (24)
#define PWM_DATA_BITW_32                     (32)
#define PWM_DATA_BITW_DEFAULT                PWM_DATA_BITW_16

/* pwm ctl_1 */

#define PWMx_CTRL_HUC(x)                     (1 << (2 + x))//chan : 0~5
#define PWMx_CTRL_HUA                        (1 << 1)
#define PWMx_CTRL_CU                         (1 << 0)

/* pwm ctl_0 */

#define PWMx_CTRL_GSM(X)                     (X << 25)//slave mode master source sel: 0 normal, 1 pwm1 co4,2 pwm1 co5,3~6 pwm2~pwm5
#define PWMx_CTRL_SMP                        (1 << 24)
#define PWMx_CTRL_OSM                        (1 << 15)
#define PWMx_CTRL_CHx_MODE_SEL(chan,X)       (X << (3 + chan*2))//0:disable,1:normal,2:programmable ,chan : 0~5
#define PWMx_CTRL_CM                         (1 << 2)
#define PWMx_CTRL_RM                         (1 << 1)
#define PWMx_CTRL_CNT_EN                     (1 << 0)

/* pwm ch_ctl0 */

#define PWMx_CH_CTL0_CHx_OL(chan, X)         (X << (4 + chan*8))//chan : 0~3
#define PWMx_CH_CTL0_CHx_SLM(chan, X)        (X << (1 + chan*8))//chan : 0~3
#define PWMx_CH_CTL0_CHx_POL_SEL(chan)       (1 << (chan*8))//chan : 0~3

/* pwm ch_ctl1 */

#define PWMx_CH_CTL1_CHx_SLM(chan, X)        (X << (1 + (chan - 4)*8))//chan : 4~5
#define PWMx_CH_CTL1_CHx_POL_SEL(chan)       (1 << ((chan - 4)*8))//chan : 4~5

#define PWM1_CH_CTL1_CHx_OL(chan, X)         (X << (4 + (chan - 4)*8))//chan : 4~7
#define PWM1_CH_CTL1_CHx_SLM(chan, X)        (X << (1 + (chan - 4)*8))//chan : 4~7
#define PWM1_CH_CTL1_CHx_POL_SEL(chan)       (1 << ((chan - 4)*8))//chan : 4~7

#define PWM1_CH_CTL2_CHx_SLM(chan, X)        (X << (1 + (chan - 8)*8))//chan : 8~9
#define PWM1_CH_CTL2_CHx_POL_SEL(chan)       (1 << ((chan - 8)*8))//chan : 8~9


/* pwm dt*/

#define PWMx_DT_CHxP_NEG(chan)                         (1 << (17 + (2*chan)))
#define PWMx_DT_CHxN_NEG(chan)                         (1 << (16 + (2*chan)))
#define PWMx_DT_CHx_DTEN(chan)                         (1 << (10 + chan))
#define PWMx_DT_DT(time)                               (time << 0)

/* pwm bthxy, x:0~5, y:a~f */
#define PWMx_BTHxy_EN                                  (1 << 24)
#define PWMx_BTHxy_REPEAT(X)                           (X << 16)
#define PWMx_BTHxy_STEP(X)                             (X << 8)
#define PWMx_BTHxy_XS(X)                               (X << 0)

/* pwm bth HL */
#define PWMx_BTHx_HL_HEN                               (1 << 21)
#define PWMx_BTHx_HL_LEN                               (1 << 20)
#define PWMx_BTHx_HL_H(X)                              (1 << 10)
#define PWMx_BTHx_HL_L(X)                              (1 << 0)

/* pwm bth ST */
#define PWMx_BTHx_ST_DIR                               (1 << 8)
#define PWMx_BTHx_ST_ST(X)                             (X << 0)

/* pwm fifo ctl */
#define PWM_FIFOCTL_PWM_SEL(X)                         (X << 1)
#define PWM_FIFOCTL_PWM_SEL_MASK                       (0x3 << 1)
#define PWM_FIFOCTL_START                              (1 << 0)
#define PWM_FIFOCTL_MODE_SHIFT                         (4)
#define PWM_FIFOCTL_MODE_MASK                          (0x7 << PWM_FIFOCTL_MODE_SHIFT)
#define PWM_FIFOCTL_MODE_NORMAL                        (0x0 << PWM_FIFOCTL_MODE_SHIFT)
#define PWM_FIFOCTL_MODE_BIT32                         (0x2 << PWM_FIFOCTL_MODE_SHIFT)
#define PWM_FIFOCTL_MODE_BIT24                         (0x3 << PWM_FIFOCTL_MODE_SHIFT)
#define PWM_FIFOCTL_MODE_BIT16                         (0x4 << PWM_FIFOCTL_MODE_SHIFT)
#define PWM_FIFOCTL_MODE_DUTY_CASE0_SHIFT              (8)
#define PWM_FIFOCTL_MODE_DUTY_CASE0(X)                 (X << PWM_FIFOCTL_MODE_DUTY_CASE0_SHIFT)
#define PWM_FIFOCTL_MODE_DUTY_CASE1_SHIFT              (16)
#define PWM_FIFOCTL_MODE_DUTY_CASE1(X)                 (X << PWM_FIFOCTL_MODE_DUTY_CASE1_SHIFT)
#define PWM_FIFOCTL_MODE_DUTY_CASE_MASK                (0xffff << PWM_FIFOCTL_MODE_DUTY_CASE0_SHIFT)

/* pwm fifosta */
#define PWM_FIFOSTA_LEVEL                              (3)
#define PWM_FIFOSTA_LEVEL_SHIFT                        PWM_FIFOSTA_LEVEL
#define PWM_FIFOSTA_LEVEL_MASK                         (0xff << PWM_FIFOSTA_LEVEL_SHIFT)
#define PWM_FIFOSTA_MAX_EMPTY_LEVEL                    (8)
#define PWM_FIFOSTA_EMPTY                              (2)
#define PWM_FIFOSTA_FULL                               (1)
#define PWM_FIFOSTA_ERROR                              (0)

/*pwm ir duty*/
#define PWM_IRDUTY_DUTY1(X)                            (X << 16)
#define PWM_IRDUTY_DUTY0(X)                            (X << 0)

/* pwm ir plx pre */
#define PWM_IRPLxPRE_OUT(X)                            (X << 16)
#define PWM_IRPLxPRE_CYCLE(X)                          (X << 0)

/* pwm ir plx post */
#define PWM_IRPLxPOST_OUT(X)                           (X << 16)
#define PWM_IRPLxPOST_CYCLE(X)                         (X << 0)

/*pwm ir ctl*/
#define PWM_IRCTL_PLED                                 (1 << 3)
#define PWM_IRCTL_CU                                   (1 << 2)
#define PWM_IRCTL_STOP                                 (1 << 1)
#define PWM_IRCTL_START                                (1 << 0)

/* pwm interrupt ctl */
#define PWM_INTCTL_IRAE                                (1 << 28)
#define PWM_INTCTL_IRSS                                (1 << 27)
#define PWM_INTCTL_FIFOHE                              (1 << 26)
#define PWM_INTCTL_G5C0                                (1 << 25)
#define PWM_INTCTL_G5REPEAT                            (1 << 24)
#define PWM_INTCTL_G4C0                                (1 << 23)
#define PWM_INTCTL_G4REPEAT                            (1 << 22)
#define PWM_INTCTL_G3C0                                (1 << 21)
#define PWM_INTCTL_G3REPEAT                            (1 << 20)
#define PWM_INTCTL_G2C0                                (1 << 19)
#define PWM_INTCTL_G2REPEAT                            (1 << 18)
#define PWM_INTCTL_G1C(X)                              (1 << (8 + X))
#define PWM_INTCTL_G1REPEAT                            (1 << 7)
#define PWM_INTCTL_G0C(X)                              (1 << (1 + X))
#define PWM_INTCTL_G0REPEAT                            (1 << 0)

/* pwm pending ctl */
#define PWM_PENDING_IRAE                               (1 << 28)
#define PWM_PENDING_IRSS                               (1 << 27)
#define PWM_PENDING_FIFOHE                             (1 << 26)
#define PWM_PENDING_G5C0                               (1 << 25)
#define PWM_PENDING_G5REPEAT                           (1 << 24)
#define PWM_PENDING_G4C0                               (1 << 23)
#define PWM_PENDING_G4REPEAT                           (1 << 22)
#define PWM_PENDING_G3C0                               (1 << 21)
#define PWM_PENDING_G3REPEAT                           (1 << 20)
#define PWM_PENDING_G2C0                               (1 << 19)
#define PWM_PENDING_G2REPEAT                           (1 << 18)
#define PWM_PENDING_G1C(X)                             (1 << (8 + X))
#define PWM_PENDING_G1REPEAT                           (1 << 7)
#define PWM_PENDING_G0C(X)                             (1 << (1 + X))
#define PWM_PENDING_G0REPEAT                           (1 << 0)
#define PWM_PENDING_REPEAT_MASK                        (0x01540081)
#define PWM_PENDING_IR_FIFO_MASK                       (0x1c000000)
#define PWM_PENDING_COMPARE_MASK                       (0x02abff7e)

#endif /* ZEPHYR_DRIVERS_PWM_CONTEXT_H_ */
