/* motion_ctrl v2.11 — 鼎立 DL-IO1824G 原厂逻辑版（v2.10 回退到 v2.8 的 0x192 处理）
 *
 * v2.11 相对 v2.10 的唯一行为变化（2026-11-14 用户实车：v2.9/v2.10 动作丢失）：
 *   0x192 过卷处理回退到 v2.8：b1 改回 d[0]、位掩码改回 0x80/0x40。
 *   v2.9/v2.10 的 0x192 改动（位掩码 0x01/0x02、字节 d[1]）导致动作
 *   丢失，先全部回退恢复动作；过卷切断暂不启用（与 v2.8 相同：d[0]
 *   恒 0x02，0x80/0x40 位恒为 0，切断永不触发）。0x192 的正确解码
 *   待离线重新核对后再单独验证，不再与动作混在一起改。
 *
 * v2.10 相对 v2.9 的唯一行为变化（2026-11-14 用户实车：v2.9 大勾不能升）：
 *   0x192 过卷字节下标更正：由 d[0] 改为 d[1]。v2.9 只改了位掩码
 *   （0x80/0x40→0x01/0x02）却没改字节下标——代码一直读 d[0]，而
 *   d[0] 恒为 0x02（.asc 第1字节），(0x02 & 0x02)≠0 使主钩过卷恒为
 *   真，主卷起阀被常切断，大勾升不起来；副钩 (0x02 & 0x01)=0 则永
 *   不切断。真正变的字节是 d[1]（.asc 第2字节）：平时 0x00、副钩
 *   0x01、主钩 0x02（upload-10.asc 实测）。本版改读 d[1]。
 *
 * v2.9 相对 v2.8 的唯一行为变化（2026-11-14 upload-10.asc 实测）：
 *   0x192 byte1 过卷位更正：副钩过卷 = bit0（0x01）、主钩过卷 = bit1
 *   （0x02）。厂家手册称 bit8（0x80）=副钩、bit7（0x40）=主钩，是错
 *   的——实测小勾顶限位器时 byte1=0x01、大勾顶限位器时 byte1=0x02。
 *   v2.8 及之前按手册查 0x80/0x40，过卷切断永不触发（安全隐患），
 *   本版改查 0x01/0x02。接近开关仍按手册 byte4 bit8（0x80），未实测。
 *
 * v2.8 相对 v2.7 的唯一行为变化（2026-11-13 晚，复核 upload-8.asc 的 0x7A3 步号帧）：
 *   副卷扬脚再更正：J2-4 副卷起由 PB9 改为 PB5（步11）、J2-5 副卷落由 PD7
 *   改为 PD10（步33）。v2.6/v2.7 的步号→GPIO 换算错了——按 kPins 表逐项数，
 *   步10=PB4、步11=PB5、步32=PD7、步33=PD10（步15=PB9、步19=PB15、
 *   步34=PD11）。v2.6 驱动的 PB15/PD11 是步19/步34，v2.7 驱动的 PB9 是
 *   步15，三者都从未在小勾动作窗口内出现过，所以两版小勾都不动是必然的，
 *   不是接线问题。步号窗口本身没错（upload-8.asc 实测：步11 为
 *   17:49:47–17:50:10，报时 17:49:53/55 落在其内；步33 为 18:02:46–
 *   18:03:09，报时 18:02:53/55 落在其内），错的只是步号查 GPIO 的那一步
 *   ——与今天早些时候“PD10（步36）”数错成 PD13 是同一类错误。
 *   本版按报时直读定案（PB5/PD10）；若 v2.8 起动、落不动，则落为 PD7
 *   （步32，延迟修正候选）；若落动、起不动，则起为 PB4（步10）。
 *   若两向都不动，先量 J2-4/J2-5 对地电压再定下一步（见 README）。
 *   其余 7 阀与逻辑不变；v2.6/v2.7 切勿再刷。
 *
 *
 * v2.7 相对 v2.6 的行为变化（2026-11-13 用户实车：v2.6 小勾前后没反应）：
 *   副卷扬脚更正：J2-4 副卷起由 PB15（步11）改为 PB9（步10）、J2-5
 *   副卷落由 PD11（步33）改为 PD7（步32）。v2.6 的 PB15/PD11 是按
 *   报时直读定的，但用户报时比真实动作晚 7~28 秒（J1939 已证实）：
 *   小勾卷起报 17:49:53/55，步10→11 换步在 17:49:48，报时在换步后
 *   5~7 秒，真实动作应在换步前、即步10；小勾落下报 18:02:53/55，
 *   步32→33 换步在 18:02:47，报时在换步后 6~8 秒，真实动作应在换步
 *   前、即步32。v2.6 刷入后小勾前后没反应，证实 PB15/PD11 不是副卷
 *   阀，改回延迟修正后的 PB9/PD7。若 v2.7 仍不动，再查 J2 接线与
 *   负载电（J2-8/J2-15）。
 *
 * v2.6 相对 v2.5 的行为变化（2026-11-13 tele_hunt upload-8.asc）：
 *   副卷扬定案：J2-4 副卷起 = PB15（步11）、J2-5 副卷落 = PD11（步33）。
 *   小勾卷起 17:49:53（另报 17:49:55亦可）落在步11 窗口内（步11
 *   17:49:48–17:50:11，两报时均在其内），小勾落下 18:02:53 落在步33
 *   窗口内。按文件 03：副卷起默认得电，副钩过卷/0x192 超时切断；
 *   副卷落默认得电、常通。至此全部 9 个阀（主控/变幅2/伸缩2/主卷2/
 *   副卷2）全部定案并接回驱动。
 *
 * v2.5 相对 v2.4 的行为变化（2026-11-13 用户实车：v2.4 变幅/伸缩全对，
 *   大勾不动——因 v2.4 卷扬阀只记录不驱动）：
 *   主卷扬接回驱动（文件 03 字面）：J1-22 主卷起 = PB11（步17），默认
 *   得电，主钩过卷/0x192 超时切断（超载切断仍关闭）；J1-23 主卷落 =
 *   PB10（步16），默认得电、常通（文件 03 无切断条件）。副卷扬
 *   J2-4/J2-5 脚未定，仍不驱动。卷扬阀是“允许”阀，实际起落由操作者
 *   卷扬手柄（液压）控制；主控阀断开即全停。
 *
 * v2.4 相对 v2.3 的行为变化（2026-11-13 tele_hunt v2.3 upload-7.asc）：
 *   伸臂阀 J1-18 定案 = PB14（步18）。旧版 tele_hunt 跳过步18/28，伸臂
 *   永不出现；v2.3 把 PB14/PD3 放回轮扫后，15:19:04 伸臂动作，0x7A3 步18
 *   窗口内（步18 开始后约 6 秒，用户报时滞后）。伸缩模式下伸臂阀得电，
 *   过卷/0x192 超时切断（文件 03）；超载切断仍关闭。至此 7 个主阀全定：
 *   J1-2=PC15、J1-4=PC13、J1-5=PE4、J1-18=PB14、J1-21=PD13、
 *   J1-22=PB11（量电压）、J1-23=PB10（量电压）。卷扬阀只记录不驱动。
 *
 * v2.3 相对 v2.2 的行为变化（2026-11-13 复核 upload-5.asc、
 *   _____0_lekv.asc，以 J1939 0x14020010x 臂角/臂长信号的动作起始
 *   时刻定案，不再以用户手表报时定步号）：
 *   1. 起幅阀脚再更正：J1-4 由 PC8（步22）改为 PC13（步24）。v2.2 的
 *      PC8 是错的——它来自用户“9:01”报时，该报时没有秒：步22 窗口
 *      09:00:53–09:01:16 与步24 窗口 09:01:39–09:02:02 都落在 09:01
 *      这一分钟内，无法区分。两轮看臂动作的 CAN 证据都指向步24：
 *      upload-5 臂角信号 10:43:01 开始爬升（步24 开始后 2 秒），
 *      lekv 臂角信号 11:04:41 开始爬升（步24 开始后 2 秒）；而步22
 *      期间（两轮）臂角全程平坦、手柄一直推着抬臂方向——PC8 不是
 *      起幅阀。用户报时普遍比 CAN 真实起始晚 7~28 秒（10:43:11 实
 *      为 10:43:01、11:05:09 实为 11:04:41），故“11:05:09 对步25
 *      PC14”亦为看表滞后所致，PC14 同样不是起幅阀。v2.2 称“PC13
 *      很可能就是副卷阀一类”亦错：PC13 就是起幅阀。
 *      ⚠️ v2.2 切勿再刷：它驱动 PC8 抬臂，抬臂不会动。
 *   2. 缩臂阀确认并接回驱动：J1-21 = PD13（步36），伸缩模式得电。
 *      lekv 臂长信号 11:08:31 开始下降 29188→260（步36 开始后 1 秒），
 *      即缩臂动作起始；步33（PD10）期间臂长平坦——此前聊天记录所写
 *      “PD10（步36）”是查表数错了，PD10 是步33，步36 是 PD13。
 *      J1-18 伸臂阀仍未定（两轮日志里臂长从未增长），伸缩模式下仍为 0。
 *      缩臂只跟模式，不参与过卷/超时切断（缩臂减小力矩，属安全方向）。
 *   3. 其余脚不变：J1-5 = PE4（步43，CAN 三次确认：10:49:32、
 *      11:11:13、11:27:21 三次趴臂起始均在步43 内）；J1-22 = PB11
 *      （步17）、J1-23 = PB10（步16），只记录、不驱动；J1-2 = PC15
 *      （步26）。tele_hunt 跳过表同步改动见 tele_hunt/src/main_mimic.c：
 *      跳过步16/17/24/26/43，不再跳过步22（PC8 未确认，须留在轮扫里；
 *      它若是 J1-18，跳过就永远找不到了）。
 * v2.1 相对 v2 的唯一行为变化：45 个 DO 脚每轮先全部置低，再按逻辑写
 * 5 个阀——其余 40 脚（卷扬/配重/推杆/油冷/空调/蜂鸣器等）不再悬空，
 * 排除“未驱动脚默认导通、把先导油偷走”这一干扰。针对 2026-11-12 实车
 * 现象：伸缩模式下手柄左推走副钩卷扬、伸缩不动（2.asc），而原厂同操作
 * 伸缩正常（2-2.asc，臂长 12.88→15.86→11.39m）。2026-11-13 tele_hunt
 * 已证实错的不止伸缩脚：起幅/落幅脚也错了（见本文件头 v2.2/v2.3），
 * PB6 自同一批旧轮扫得出、已随 v2.2 撤下；PC13 已证实是起幅阀
 * （见 v2.3），不是副卷阀。伸臂阀 J1-18 已定 = PB14（见 v2.4）。
 *
 * 一句话行为：v1.1 的动作逻辑按文件 03 字面执行（主令只门控主控阀
 * J1-2；变幅阀按模式常通，先导选方向；过卷 0x192 或超时切断落幅阀；
 * 超载切断仍关闭），并增加原厂通讯骨架——NMT 状态机（0x001
 * 启动、0x708 心跳、8 秒主机心跳超时只报警不锁阀）、最小 SDO 服务
 * （0x608/0x588，厂家 0x43 读 / 0x2F-0x23 写方言）、100ms PDO（0x198
 * 臂长、0x1A8 角度、0x1B8 压力、0x1F8 IO 状态、0x298 吊重、0x2A8 幅度
 * 高度、0x2D8 故障位图），使 DIS101A 屏像认原厂一样认出本固件。
 * 0x7A0/0x7A2 自研诊断帧保留，供台架对照。
 * 例外（v2.4）：无。5 阀全部按文件 03 字面执行；过卷切断切 J1-5 与 J1-18。
 *
 * 依据（2026-11-12 采集）：
 *   文件 03《输入输出逻辑---初版》58 行（阀逻辑字面为准）；
 *   厂家手册 V1.3.0（NMT 0x001、0x708/0x718 心跳、SDO 0x43/0x60 方言、
 *     0x2002 PDO 周期 n×10ms 默认 100ms）；
 *   upload-3.asc 原厂基线（0x708=[05 00 03] 运行态；0x1F8 位图；
 *     0x298 额定/显示/百分比×100/修正前；0x192 恒为 02 00 00 00 01 00
 *     02 00；屏每 ~2.5s 读 SDO 0x2010，屏不发 0x718 主机心跳）。
 *
 * v2 相对 v1.1 的唯一行为变化（除新增通讯外）：变幅/伸缩阀不再以主令
 * 为门控——文件 03 字面是“默认得电/失电”且无主令条件，v1 的主令门控
 * 属偏离原厂；主控阀 J1-2 仍由主令门控，无油压时阀得电亦不动。
 * 明天台架对照原厂验证：主令断开+变幅模式时 J1-4 是否 24V。
 *
 * 未做（待定，不猜）：
 *   卷扬脚已确认 J1-22=PB11（步17）、J1-23=PB10（步16），本版无卷扬
 *   逻辑、一律不驱动；推杆/蜂鸣器/配重/油冷/空调输出脚步号未测，
 *   一律不驱动；J1-7/J1-8/J1-14/J1-15/J2-12/J2-13 的
 *   DI 格子未定位，强制/超载解除逻辑未接；臂长/角度来源 record 11/12
 *   未定（0x392/0x492 已排除），PDO 里发 0；P1/P2 压力换算用假定
 *   （250Ω 采样、PT400 量程 0~400bar、4mA 活零点），台架核对；
 *   0x1B8 bytes4-7 未识别（基线恒为 596/36），v2 发 0；参数不存
 *   Flash（SDO 0x1010 只应答），掉电丢失；扩展 TPDO（0x1C8/0x1D8/
 *   0x2B8/0x2C8/0x388…0x4D8）暂不发送。
 *
 * 阀脚映射（步号 = 45 脚 kPins 表 1-based 索引；J1-2 由用户 2026-11-12
 * 11:59 再确认 0x1A=26；J1-4/J1-5/J1-21 由 2026-11-13 tele_hunt
 * upload-5.asc、_____0_lekv.asc 的 J1939 动作起始时刻定案，
 * J1-22/J1-23 由 upload-4.asc 精确到秒的报时定案，见本文件头 v2.3）：
 *   J1-2  主控阀   步 26 = PC15（tele_hunt 跳过，未复核；v1 实车回转
 *                     正常佐证）
 *   J1-4  起幅阀   步 24 = PC13（2026-11-13 CAN 再更正；v2.2 的 PC8/步22
 *                     作废，旧 PB14/步18 亦作废）
 *   J1-5  落幅阀   步 43 = PE4（2026-11-13 更正，旧 PD3/步28 作废）
 *   J1-22 主卷起   步 17 = PB11（2026-11-13 新确认，只记录、不驱动）
 *   J1-23 主卷落   步 16 = PB10（2026-11-13 新确认，只记录、不驱动）
 *   J1-18 伸臂阀   步 18 = PB14（2026-11-13 tele_hunt v2.3 确认；
 *                     旧 PC13/步24 是起幅阀，旧 PB6/步12 作废）
 *   J1-21 缩臂阀   步 36 = PD13（2026-11-13 CAN 确认；旧 PB6/步12 作废；
 *                     注意“PD10（步36）”是数错表，PD10 是步33）
 * 绝不驱动 J1-3（油路切换阀，本车未接线）。
 *
 * 过卷信号来源：臂头控制器 QH6546 经 CAN ID 0x192（40ms 周期）发来，
 * 本车 J2-1/J2-2/J1-11 均为空脚，过卷与接近开关不走模块 DI。
 *   ID 192 byte1 bit1（0x02）= 主钩过卷，byte1 bit0（0x01）= 副钩过卷
 *   （upload-10.asc 2026-11-14 实测：小勾顶限位器 byte1=0x01、大勾顶
 *   限位器 byte1=0x02；厂家手册称 bit8/bit7 是错的，v2.8 及之前按手册
 *   查 0x80/0x40 导致切断永不触发，v2.9 改查 0x01/0x02）
 *   byte4 bit8 = 接近开关触发（本版只记录，暂不参与切断）。
 * 超时判故障：>500ms 未收到 ID 192 即视为故障态，同样切断 J1-5 与 J1-18
 * （v2.4 起伸臂阀已接回，切断范围为落幅阀+伸臂阀；缩臂阀不参与切断）。
 * 上电后收到第一帧 192 之前即为超时态。
 *
 * 逻辑依据：厂家《输入输出逻辑---初版》文件 03（已与电气原理图核对）。
 * 与文件 04 的分歧（待用户定夺，见 README）：04 要求过卷只切对应钩的
 * 起钩阀、超载禁缩臂；本版按 03 执行，但伸缩阀未定故过卷只切 J1-5
 * （J1-18 待真脚定后再接回切断范围），超载不切缩臂。
 *
 * 基础设施复用 freq_demo（已台架验证）：寄存器定义、clock_force_hsi16()、
 * adc_init()/adc_read()、can_init_250k()、can_send()、Bus-Off 自恢复、
 * IWDG 喂狗、PA12 双闪心跳、SysTick 1ms 轮询、5ms 主循环节拍。
 * 打包基线：_estack=0x20006538、产物填 0xFF 至 189,551 字节、文件须名
 * dl1824.bin（见 build.sh）。仅限台架/实车发动机熄火状态验证。
 */
#include <stdint.h>
#include "torque.h"
#include "calibration_store.h"
uint32_t cal_flash_status(void); /* FMC status of last failed program_word */
/* Rounded mm², pi/4 scaled by 10^9. JTC12 bore/rod in mm. */
#define AREA_MM2(d,r) ((((d)*(d)-(r)*(r))*785398163ull+500000000ull)/1000000000ull)
#define JTC_BORE 210u
#define JTC_ROD 160u
#include "rated_jtc12.h"

#define REG32(a) (*(volatile uint32_t *)(a))
/* GPIO */
#define GPIOA_BASE 0x40020000u
#define GPIOB_BASE 0x40020400u
#define GPIOC_BASE 0x40020800u
#define GPIOD_BASE 0x40020C00u
#define GPIOE_BASE 0x40021000u
#define MODER(b)  REG32((b) + 0x00u)
#define PUPDR(b)  REG32((b) + 0x0Cu)
#define ODR(b)    REG32((b) + 0x14u)
#define BSRR(b)   REG32((b) + 0x18u)
#define AFRL(b)   REG32((b) + 0x20u)
/* RCC */
#define RCC_AHB1ENR REG32(0x40023830u)
#define RCC_APB1ENR REG32(0x40023840u)
#define RCC_APB2ENR REG32(0x40023844u)
/* SysTick */
#define STK_CTRL REG32(0xE000E010u)
#define STK_LOAD REG32(0xE000E014u)
#define STK_VAL  REG32(0xE000E018u)
/* ADC */
#define ADC1_BASE 0x40012000u
#define ADC2_BASE 0x40012100u
#define ADC3_BASE 0x40012200u
#define ADC_CCR   REG32(0x40012304u)
#define ADC_SR(b)   REG32((b) + 0x00u)
#define ADC_CR2(b)  REG32((b) + 0x08u)
#define ADC_SMPR1(b) REG32((b) + 0x0Cu)
#define ADC_SMPR2(b) REG32((b) + 0x10u)
#define ADC_SQR1(b) REG32((b) + 0x2Cu)
#define ADC_SQR3(b) REG32((b) + 0x34u)
#define ADC_DR(b)   REG32((b) + 0x4Cu)
/* CAN1 */
#define CAN1_BASE 0x40006400u
#define CAN_MCR  REG32(CAN1_BASE + 0x00u)
#define CAN_MSR  REG32(CAN1_BASE + 0x04u)
#define CAN_TSR  REG32(CAN1_BASE + 0x08u)
#define CAN_RF0R REG32(CAN1_BASE + 0x0Cu)
#define CAN_BTR  REG32(CAN1_BASE + 0x1Cu)
#define CAN_FMR  REG32(CAN1_BASE + 0x200u)
#define CAN_FM1R REG32(CAN1_BASE + 0x204u)
#define CAN_FS1R REG32(CAN1_BASE + 0x20Cu)
#define CAN_FFA1R REG32(CAN1_BASE + 0x214u)
#define CAN_FA1R REG32(CAN1_BASE + 0x21Cu)
#define CAN_F0R1 REG32(CAN1_BASE + 0x240u)
#define CAN_F0R2 REG32(CAN1_BASE + 0x244u)
#define CAN_TI0R  REG32(CAN1_BASE + 0x180u)
#define CAN_TDT0R REG32(CAN1_BASE + 0x184u)
#define CAN_TDL0R REG32(CAN1_BASE + 0x188u)
#define CAN_TDH0R REG32(CAN1_BASE + 0x18Cu)
#define CAN_RI0R  REG32(CAN1_BASE + 0x1B0u)
#define CAN_RDT0R REG32(CAN1_BASE + 0x1B4u)
#define CAN_RDL0R REG32(CAN1_BASE + 0x1B8u)
#define CAN_RDH0R REG32(CAN1_BASE + 0x1BCu)

#define WAIT_LIMIT   100000u    /* 轮询等待计数上限，超时放弃不挂死 */
#define ID_STATUS    0x7A0u     /* 250ms 状态帧（无条件发送） */
#define ID_RAWGROUP  0x7A2u     /* 每秒一组：12 路通道一个槽的原始值 */
#define ID_QH6546    0x192u     /* 0x192：臂头控制器 QH6546（过卷/接近），实车总线核实 2026-11-12：40ms 周期；v1 误作 0xC0 全程超时 */

/* ---- 原厂通讯：节点与帧 ID（厂家手册 V1.3.0 + upload-3 基线） ---- */
#define NODE_ID        8u        /* 本节点 nodeID（SDO 0x2001 可改，v2 只存不换） */
#define ID_NMT         0x001u    /* 主机→节点：NMT 管理帧（DLC 2：cmd, nodeID） */
#define ID_HOST_HB     0x718u    /* 主机心跳 0x710+nodeID，1 字节 [0x01]，1000ms */
#define ID_NODE_HB     0x708u    /* 本机心跳 0x700+nodeID，3 字节 [status, com, hw_id=0x03] */
#define ID_SDO_RX      0x608u    /* SDO 请求 0x600+nodeID */
#define ID_SDO_TX      0x588u    /* SDO 回应 0x580+nodeID */
#define ID_PDO_LEN     0x198u    /* 臂长 0x190+nodeID（0.01m） */
#define ID_PDO_ANG     0x1A8u    /* 角度 0x1A0+nodeID（0.01°） */
#define ID_PDO_PRES    0x1B8u    /* 压力 0x1B0+nodeID（0.01MPa） */
#define ID_PDO_IO      0x1F8u    /* IO 状态 0x1F0+nodeID */
#define ID_PDO_WGT     0x298u    /* 吊重 0x290+nodeID（0.01t / 百分比×100） */
#define ID_PDO_AMP     0x2A8u    /* 幅度高度 0x2A0+nodeID（0.01m） */
#define ID_PDO_FLT     0x2D8u    /* 故障位图 0x2D0+nodeID（自研位定义，见下） */
#define ID_PDO_SEC     0x2F8u    /* 臂节到位状态 0x2F0+nodeID（原厂: CF=到位, 3F=切换中） */
#define HOST_HB_TIMEOUT_MS 8000u /* 8 秒无主机心跳判通信故障（手册），只报警不锁阀 */
#define PDO_PERIOD_DEFAULT 10u   /* 0x2002 默认值 10（×10ms = 100ms） */

/* NMT 状态（0x708 byte0；手册值） */
#define NMT_INIT  0x00u
#define NMT_STOP  0x04u
#define NMT_OPER  0x05u
#define NMT_PREOP 0x7Fu

/* 0x2D8 故障位图（自研定义；厂家位图无文档，基线全 0） */
#define FLT_QH_TIMEOUT (1u << 0) /* ID 0x192 超时（>500ms） */
#define FLT_HOST_TIMEOUT (1u << 1) /* 主机心跳超时（>8s） */
#define FLT_P1_OPEN    (1u << 2) /* P1 断线（原始值 <=16，断线实测 0） */
#define FLT_P2_OPEN    (1u << 3) /* P2 断线 */

#define P_RAW_OPEN 16u
#define P_RAW_MAX 2390u /* 沿用 Muse 输入上限，独立于五点插值末点，待本车核实 */
#define P_MPA_MAX_001 4000u
/* 本机 ADC→压力先按各自实测五点电流标定；屏幕 AD 是厂家量纲，不能把
 * 本机 ADC 原值直接当厂家 AD。厂家 AD/MPa 拟合只用于口径互换。 */
static const uint16_t kP1CalRaw[5] = {37u, 1201u, 1798u, 2085u, 2279u};
static const uint16_t kP2CalRaw[5] = {68u, 1203u, 1773u, 2089u, 2282u};
static const uint16_t kPCalMa001[5] = {410u, 810u, 1210u, 1610u, 2010u};

/* ================= 待填：DI 输入通道（实车 DI-HUNT 定位后填入） ================
 * 含义：该开关在 0x7A2 全矩阵中的位置。(slot, ch) —— slot = 多路复用槽号
 * 0..7，ch = kChans 索引 0..11。-1 = 未确认；任一为 -1 即进入 DI-HUNT
 * 模式（已确认阀输出强制断开，只发诊断帧）。填入两个数后即为动作程序。
 * DI_MODE_INVERT：若实测 J1-10 高电平对应变幅（与假设相反），改成 1。 */
#define DI_MASTER_SLOT  (1)     /* J1-6 主令开关：槽号，2026-11-12 实测（J1-6-2.asc，24V 持续接 8~96s） */
#define DI_MASTER_CH    (9)     /* J1-6 主令开关：kChans 索引 9=PC2（ADC2 IN12），通 24V 时 4095、断开时 7；同格 ch1（PA6）同步 3007，可作印证 */
#define DI_MODE_SLOT    (3)     /* J1-10 变幅/伸缩切换：槽号，2026-11-12 实测（J1-10.asc，24V 持续接约 6~58 秒） */
#define DI_MODE_CH      (9)     /* J1-10 变幅/伸缩切换：kChans 索引 9=PC2（ADC2 IN12），通 24V 时 4095、断开时 7；同格 ch1（PA6）同步 3008，可作印证；极性待实车核对（DI_MODE_INVERT） */
#define DI_OVLD_SLOT    (2)     /* J1-8 超载钥匙：2026-12-10 台架定位，通24V时槽2路9=4065 */
#define DI_OVLD_CH      (9)
#define DI_MODE_INVERT  0       /* 模式极性：0=J1-10 高为伸缩（文件 03），1=反之 */
#define DI_HIGH_RAW     2048u   /* DI 判高阈值（半量程暂定；HUNT 实测出真实高/低电平后校准） */

/* 其余开关 DI 格子（未定位，-1；定位方法与 J1-6/J1-10 相同：拨动开关看
 * 0x7A2 哪格跳变。定位前相关逻辑不接线、不驱动） */
#define DI_FORCE_SLOT   (4)     /* J1-7 强制开关：2026-12-10 台架定位，通24V时槽4路9=4065 */
#define DI_FORCE_CH     (9)
#define DI_OVLKEY_SLOT  (-1)     /* J1-8 超载钥匙（解除超载限制） */
#define DI_OVLKEY_CH    (-1)
#define DI_CW_FWD_SLOT  (-1)     /* J1-15 配重前移开关 */
#define DI_CW_FWD_CH    (-1)
#define DI_CW_BWD_SLOT  (-1)     /* J1-14 配重后移开关 */
#define DI_CW_BWD_CH    (-1)
#define DI_PSH_EXT_SLOT (1)      /* J2-13 推杆伸到位=六节: 2026-12-14矩阵对比, 六节槽1路8=4063/路0=3372, 五节3615/1205(漏电残压,阈值取3900) */
#define DI_PSH_EXT_CH   (8)
#define DI_PSH_RET_SLOT (6)      /* J2-12 推杆缩到位=五节: 五节槽6路8=4064/路0=3371, 六节为0 */
#define DI_PSH_RET_CH   (8)

/* P1/P2 压力输入格子（2026-12-09 台架灌电流实测：P1=槽0路1、P2=槽6路1；
 * 原认的路9 饱和 4067 不可用。步0全低基线下前端即已工作，无使能脚） */
#define P1_SLOT 0
#define P1_CH   1
#define P2_SLOT 6
#define P2_CH   1

/* 超载切断：已实现、默认关闭。原因：P1/P2 未标定、无臂长/角度输入，
 * 力矩百分比算不出来；现在打开只会误切。待标定完成后再置 1。 */
#define OVERLOAD_CUT_ENABLE 0

/* ID 192 超时门限：>500ms 未收到即判通信故障（切断 J1-5 与 J1-18；
   J1-21 已接回但不参与切断）。 */
#define QH6546_TIMEOUT_MS 500u

/* ---- 已确认的阀输出（v2.7：驱动这 9 脚；绝不碰 J1-3） ---- */
typedef struct { uint32_t base; uint8_t pin; } Pin;
static const Pin kValveMaster = {GPIOC_BASE, 15};  /* J1-2  主控阀  步26 PC15 */
static const Pin kValveLuffUp = {GPIOC_BASE, 13};  /* J1-4  起幅阀  步24 PC13（v2.3 CAN 再更正） */
static const Pin kValveLuffDn = {GPIOE_BASE, 4};   /* J1-5  落幅阀  步43 PE4（v2.2 更正） */
static const Pin kValveTeleUp = {GPIOB_BASE, 14};  /* J1-18 伸臂阀  步18 PB14（v2.4 tele_hunt 确认） */
static const Pin kValveTeleDn = {GPIOD_BASE, 13};  /* J1-21 缩臂阀  步36 PD13（v2.3 CAN 确认） */
static const Pin kValveWinchMainUp = {GPIOB_BASE, 11};  /* J1-22 主卷起 步17 PB11（v2.5 接回，量电压确认） */
static const Pin kValveWinchMainDn = {GPIOB_BASE, 10};  /* J1-23 主卷落 步16 PB10（v2.5 接回，量电压确认） */
static const Pin kValveWinchAuxUp = {GPIOB_BASE, 5};  /* J2-4 副卷起 步11 PB5（v2.8 按 kPins 表重数：步10=PB4、步11=PB5；v2.7 的 PB9=步15、v2.6 的 PB15=步19，作废） */
static const Pin kValveWinchAuxDn = {GPIOD_BASE, 10}; /* J2-5 副卷落 步33 PD10（v2.8 按 kPins 表重数：步32=PD7、步33=PD10；v2.7 的 PD7=步32 为延迟修正候选、v2.6 的 PD11=步34，作废） */
static const Pin kPressureEnableP1 = {GPIOB_BASE, 9}; /* 步15 PB9：大腔压力采样使能，2026-12-12 台架轮巡命中（P1 AD 2946->496），必须常高 */
static const Pin kPressureEnableP2 = {GPIOB_BASE, 6}; /* 步12 PB6：小腔压力采样使能，2026-12-12 台架轮巡命中（P2 AD 2948->496），必须常高 */

/* ================= 屏蔽：推杆输出 J2-17/J2-18（2026-11-16） =================
 * 事故：实车刷入 diag_e1（前半 22 脚置高）后，次日 6 节臂推杆
 * （J2-17 推杆伸 线154 / J2-18 推杆缩 线155）被顶到头仍持续得电憋压，
 * 输出驱动烧坏，旧 DL-IO1824G 报废（约 2000 元），换新控制器+原厂程序才恢复。
 * PA9/PA10 仅作下拉输入，保留 kPins 原始步号 6/7 以便对照接线图。
 * 通用输出初始化和每轮清零均跳过这两脚，无推杆输出命令。
 * J1-3 油路切换阀（本车未接线）同样永不驱动。
 * 输入与输出严格区分：输入脚 J1-6/7/8/10/11/12/13/14/15、J2-1/2/12/13
 * 走 ADC 采样，在 main() 里配成模拟模式（gpio_analog），不在 kPins 输出
 * 表里——任何代码都不得把它们配成输出或写 24V，向开关/传感器回灌 24V
 * 会烧输入回路。推杆以后要驱动，必须先在台架上测出步号并接上限位互锁
 * （J2-12 缩到位 / J2-13 伸到位），驱动时到位必须立即断电。
 * ========================================================================== */
/* 45 个历史编号，PA9/PA10 除外，未启用的 DO 维持低电平。 */
static const Pin kPins[] = {
    /*  1- 8 */ {GPIOA_BASE,0},{GPIOA_BASE,1},{GPIOA_BASE,2},{GPIOA_BASE,3},
                {GPIOA_BASE,8},{GPIOA_BASE,9},{GPIOA_BASE,10},{GPIOA_BASE,11},
    /*  9-19 */ {GPIOB_BASE,3},{GPIOB_BASE,4},{GPIOB_BASE,5},{GPIOB_BASE,6},
                {GPIOB_BASE,7},{GPIOB_BASE,8},{GPIOB_BASE,9},{GPIOB_BASE,10},
                {GPIOB_BASE,11},{GPIOB_BASE,14},{GPIOB_BASE,15},
    /* 20-26 */ {GPIOC_BASE,6},{GPIOC_BASE,7},{GPIOC_BASE,8},{GPIOC_BASE,9},
                {GPIOC_BASE,13},{GPIOC_BASE,14},{GPIOC_BASE,15},
    /* 27-38 */ {GPIOD_BASE,2},{GPIOD_BASE,3},{GPIOD_BASE,4},{GPIOD_BASE,5},
                {GPIOD_BASE,6},{GPIOD_BASE,7},{GPIOD_BASE,10},{GPIOD_BASE,11},
                {GPIOD_BASE,12},{GPIOD_BASE,13},{GPIOD_BASE,14},{GPIOD_BASE,15},
    /* 39-45 */ {GPIOE_BASE,0},{GPIOE_BASE,1},{GPIOE_BASE,2},{GPIOE_BASE,3},
                {GPIOE_BASE,4},{GPIOE_BASE,7},{GPIOE_BASE,15},
};
#define PIN_COUNT (sizeof(kPins) / sizeof(kPins[0]))

/* PE12-14 选槽编码：槽号 3 位比特反序（已从原厂固件解码定案） */
static const uint8_t kMuxCode[8] = {0, 4, 2, 6, 1, 5, 3, 7};

typedef struct { uint32_t adc; uint8_t ch; uint8_t code; } AdcChan;
/* code 编码：(ADC序号<<4)|通道号，ADC1=0x0、ADC2=0x1、ADC3=0x2 */
static const AdcChan kChans[] = {
    {ADC1_BASE, 13, 0x0D}, {ADC1_BASE, 6, 0x06}, {ADC1_BASE, 15, 0x0F},
    {ADC1_BASE, 8, 0x08},  {ADC1_BASE, 9, 0x09}, {ADC1_BASE, 7, 0x07},
    {ADC1_BASE, 4, 0x04},  {ADC1_BASE, 5, 0x05},   /* PA4/PA5 未用对 */
    {ADC2_BASE, 14, 0x1E}, {ADC2_BASE, 12, 0x1C},  /* PC4 / PC2(压力) */
    {ADC3_BASE, 11, 0x2B}, {ADC3_BASE, 10, 0x2A},
};
#define NCH (sizeof(kChans) / sizeof(kChans[0]))

/* ---- 运行态（ID 192 解码结果） ---- */
static uint8_t g_over_hoist_main = 0;  /* 主钩过卷（ID 192 byte1 bit1=0x02，upload-10.asc 2026-11-14 实测） */
static uint8_t g_over_hoist_aux = 0;   /* 副钩过卷（ID 192 byte1 bit0=0x01，upload-10.asc 2026-11-14 实测） */
static uint8_t g_proximity = 0;        /* 接近开关（ID 192 byte4 bit8，v1 只记录） */
static uint32_t g_qh6546_last_ms = 0;  /* 上次收到 ID 192 的 ms 时刻（初值 0=超时态） */
static uint16_t g_raw[8][NCH];         /* 全部 8 槽 × 12 路原始值矩阵（供 0x7A2 轮发） */
static uint16_t g_sweep_max = 0;       /* 本轮全矩阵最大值（供 0x7A0 字节 6-7） */

/* ---- 原厂通讯运行态 ---- */
static uint8_t  g_nmt_state = NMT_INIT;   /* 上电先 INIT（发一次 0x00 心跳）后转 PREOP */
static uint8_t  g_com_ok = 0;             /* 主机心跳 8 秒内收到过（0x708 byte1） */
static uint32_t g_host_hb_last_ms = 0;    /* 上次收到 0x718 的 ms 时刻 */
static uint8_t  g_hb_init_sent = 0;       /* INIT 心跳已发过 */
static uint8_t  g_hb_stop_sent = 0;       /* STOP 心跳已发过 */
static uint8_t  g_pdo_period = PDO_PERIOD_DEFAULT; /* 0x2002：n×10ms，默认 10=100ms */
static uint32_t g_duty = 0x18u;           /* SDO 0x2010 工况（原厂实车读回0x18=3倍率; 旧0x20屏显4X） */
static uint32_t g_struct = 0u;            /* SDO 0x2011 结构参数（v2 只存不应用） */
static uint32_t g_vehicle = 0x20u;        /* SDO 0x2022 车型（0x20=32 JTC12H6C-1; 屏源码modelType=32才显示臂节图标, 0x22=34不显示） */
static uint8_t g_sec_state = 0x01u;
/* 0x1F8 byte7: 03六节到位/05五节到位/01切换中或信号矛盾 */
static uint32_t g_baud = 3u;              /* SDO 0x2000 波特率（3=250K；v2 只存不换） */
static uint32_t g_nodeid = NODE_ID;       /* SDO 0x2001 节点号（v2 只存不换） */
static uint16_t g_p1_raw = 0;             /* P1 本机 ADC 均值（slot0/ch1） */
static uint16_t g_p2_raw = 0;             /* P2 本机 ADC 均值（slot6/ch1） */
static uint16_t g_p1_factory_ad = 0;      /* 屏幕厂家量纲 AD，不是本机 ADC 原值 */
static uint16_t g_p2_factory_ad = 0;
static uint16_t g_p1_001mpa = 0;          /* P1 厂家口径压力（0.01MPa） */
static uint16_t g_p2_001mpa = 0;
static uint8_t g_p1_sample_fault = 1u;
static uint8_t g_p2_sample_fault = 1u;
/* ---- 力限算法输入（2026-12-09 接入）：L/θ 按安卓屏帧格式收
 * 0x198 字节6-7 臂长(0.01m)、0x1A8 字节2-3 角度(0.01°，有符号)。
 * 台架由上位机按此格式喂帧联调；实车传感器帧定位后改 ID 即可。
 * 参数暂用 JTC12 参考值（vehicle_params_reference.md），切断关闭。 */
static int32_t g_len_cm = 0;
static int32_t g_ang_cdeg = 0;
static uint16_t g_len_raw = 0;  /* 拉线盒长度原始值（回显 0x198 bytes0-1，同原厂） */
static uint16_t g_ang_raw = 0;  /* 拉线盒角度原始值（回显 0x1A8 bytes0-1，同原厂） */
static uint32_t g_len_last_ms = 0, g_ang_last_ms = 0;
static uint8_t g_len_seen = 0, g_ang_seen = 0;
#define TORQUE_INPUT_TIMEOUT_MS 1000u /* 输入超时后停止发布计算结果，周期需实车确认 */
static torque_out_t g_torque;
static int g_torque_ok = 0;
/* B候选诊断并行 (2026-12-31): P2候选=0.0486*(P2原始均值-189)MPa,
 * 保留现行K/C(默认895/-42), 不加方向补偿/五六节残差/显示滤波。
 * 只经0x2C8空字节给屏诊断显示并随ASC留存, 不进0x298/额定/百分比/
 * 报警/故障位/标定/切断。系数未经压力标准验证, 不是保护定版。 */
static int32_t g_diag_b_weight_centi_t = 0;
static uint16_t g_diag_b_p2_001mpa = 0;
static int g_diag_b_ok = 0;
/* D力臂诊断并行 (2026-12-31): 与B候选同输入同K/C, 仅力臂计入油缸上
 * 铰点垂臂偏移D=0.385m(结构表值, 实物未核)。0x2C8与B候选交替发送
 * (标志0xD1/B1), 同屏同报文隔离D效应。诊断专用, 不进0x298/额定/
 * 百分比/报警/故障位/标定/切断, 不是保护定版。 */
static int32_t g_diag_d_weight_centi_t = 0;
static int g_diag_d_ok = 0;
/* Muse 3a48e3a: 1 means 1 per mille. Zero is the legacy full-scale fallback.
 * The commissioning channel writes only K/C, never the grid multiplier. */
static torque_cal_t kTorqueCal = {
    .cyl_a1_mm2 = AREA_MM2(JTC_BORE,0), .cyl_a2_mm2 = AREA_MM2(JTC_BORE,JTC_ROD), /* JTC12 活塞21/杆16cm，2026-12-10 结构表为准 */
    .hook_centi_t = 20 /* 钩重0.2t，用户2026-12-09确认 */, .k_scale_permille = CAL_DEFAULT_6_K, .corr_centi_t = CAL_DEFAULT_6_C, .corr_grid_scale_permille = 1,
    .hinge_d_cm = -150, .hinge_h0_cm = 273 /* 厂家19点 H-Lsinθ=2.73m */, .cut_enable = 0,
};
static torque_cal_t kTorqueCal5 = {
    .cyl_a1_mm2 = AREA_MM2(JTC_BORE,0), .cyl_a2_mm2 = AREA_MM2(JTC_BORE,JTC_ROD),
    .hook_centi_t = 20, .k_scale_permille = CAL_DEFAULT_5_K, .corr_centi_t = CAL_DEFAULT_5_C,
    .corr_grid_scale_permille = 1,
    .hinge_d_cm = -150, .hinge_h0_cm = 273, .cut_enable = 0,
};
/* 屏标定以到位 DI 为准，0x2028 的请求值没有选择参数组的权限。 */
static cal_reel_t g_reel = {12371, -377, 2429, -943};
static int g_pressure_ready;
static void torque_filter_reset(void);
static cal_context_t calibration_context(void)
{
    cal_context_t c = {g_vehicle, g_duty, g_struct,
                       g_sec_state == 0x05u ? 5u : g_sec_state == 0x03u ? 6u : 0u};
    return c;
}

static void calibration_apply(void)
{
    cal_context_t c = calibration_context();
    cal_coefficients(5, c, &kTorqueCal5.k_scale_permille, &kTorqueCal5.corr_centi_t);
    cal_coefficients(6, c, &kTorqueCal.k_scale_permille, &kTorqueCal.corr_centi_t);
    cal_reset();
    torque_filter_reset();
    g_torque_ok = 0;
}

/* 结构参数跟车型走 (2026-12-29 用户定): 基本臂长/活塞/杆径/铰点高/钩重按车型表,
 * 拉线零点由结构基本臂长对实车原始值反算: len_c = basic_cm - len_k*raw_at_basic/10000。
 * 32=JTC12H6C-1: 基本8.80m, 实车raw1016 -> -377。其他车型标定后在此加行。 */
typedef struct { uint32_t code; int32_t basic_cm; int32_t raw_at_basic;
                 uint32_t bore_mm; uint32_t rod_mm; int32_t hinge_h0_cm; int32_t hook_centi_t; int32_t ang_corr_cdeg; int32_t amp_corr_cm; int32_t len_k; } vehicle_params_t;
static const vehicle_params_t kVehicleParams[] = {
    {32u, 880, 1016, 210u, 160u, 273, 20, -140, 96, 12445}, /* JTC12H6C-1; 2026-12-29角度仪19.3对屏显20.7, 实际幅度大0.3 */
};
static int32_t g_amp_corr_cm = 0;
static void vehicle_reel_apply(void)
{
    const vehicle_params_t *vp = 0;
    for (unsigned i = 0; i < sizeof(kVehicleParams)/sizeof(kVehicleParams[0]); i++)
        if (kVehicleParams[i].code == g_vehicle) vp = &kVehicleParams[i];
    if (!vp) { g_reel.len_k = 12371; g_reel.len_c = -355; g_amp_corr_cm = 0; return; } /* 未标定车型暂用旧零点 */
    if (cal_sensor_vehicle() != vp->code) {
        /* 无保存的传感器标定时用车型表两点值: AD1016=8.80m AD3523=40.00m */
        g_reel.len_k = vp->len_k;
        g_reel.len_c = vp->basic_cm - (int32_t)((int64_t)g_reel.len_k * vp->raw_at_basic / 10000);
        g_reel.ang_k = 2429;
        g_reel.ang_c = -943 + vp->ang_corr_cdeg; /* 无传感器标定时角度截距须含车型修正-140, 否则角度偏高1.4deg致空钩偏大 */
        }
    kTorqueCal.cyl_a1_mm2 = AREA_MM2(vp->bore_mm, 0);
    kTorqueCal.cyl_a2_mm2 = AREA_MM2(vp->bore_mm, vp->rod_mm);
    kTorqueCal5.cyl_a1_mm2 = kTorqueCal.cyl_a1_mm2;
    kTorqueCal5.cyl_a2_mm2 = kTorqueCal.cyl_a2_mm2;
    kTorqueCal.hinge_h0_cm = vp->hinge_h0_cm;
    kTorqueCal5.hinge_h0_cm = vp->hinge_h0_cm;
    g_amp_corr_cm = vp->amp_corr_cm;
    kTorqueCal.hook_centi_t = vp->hook_centi_t;
    kTorqueCal5.hook_centi_t = vp->hook_centi_t;
}
static int param_load(void)
{
    int loaded = cal_load(&g_reel);
    vehicle_reel_apply();
    calibration_apply();
    g_len_seen = g_ang_seen = 0;
    return loaded;
}

/* Muse 3a48e3a: both arms use this legacy grid at 1 per mille.
 * Interpolate first, then truncate. High angles can still contribute -0.01/-0.02 t. */
static const int32_t kCorrAng[14] = {0, 1000, 2000, 3000, 3500, 4000, 4500, 5000, 5500, 6000, 6500, 7000, 7500, 8000};
static const int32_t kCorrLen[10] = {880, 1000, 1200, 1510, 1800, 2000, 2338, 2816, 3312, 3862};
static const int32_t kCorrDelta[140] = {
    65, 12, -45, -111, -150, -194, -246, -308, -387, -490, -635, -854, -1233, -2058,
    98, 51, 1, -57, -90, -129, -175, -230, -300, -392, -521, -717, -1059, -1810,
    141, 103, 62, 14, -15, -47, -85, -132, -191, -268, -378, -546, -843, -1504,
    192, 162, 130, 92, 70, 44, 13, -24, -72, -135, -225, -365, -614, -1184,
    230, 205, 178, 147, 128, 106, 80, 49, 8, -46, -124, -246, -466, -978,
    252, 230, 207, 178, 161, 142, 118, 90, 53, 3, -68, -181, -386, -868,
    252, 230, 207, 178, 161, 142, 118, 90, 53, 3, -68, -181, -386, -868,
    252, 230, 207, 178, 161, 142, 118, 90, 53, 3, -68, -181, -386, -868,
    252, 230, 207, 178, 161, 142, 118, 90, 53, 3, -68, -181, -386, -868,
    252, 230, 207, 178, 161, 142, 118, 90, 53, 3, -68, -181, -386, -868,
};
static const torque_corr_grid_t kCorrGrid = {
    .angle_centi_deg = kCorrAng, .len_cm = kCorrLen,
    .delta_centi_t = kCorrDelta, .n_ang = 14, .n_len = 10,
};

/* Separate five-section empty-hook residual, in hundredths of a tonne.
 * Muse's six-section residual table is all zero. */
static const int32_t kCorr5Len[] = {900, 1500, 1900, 2300, 2800, 3400};
static const int32_t kCorr5Ang[] = {3000, 4500, 6000, 7000, 8000};
static const int32_t kCorr5Delta[] = {
    -30, -30, -30, -30, -30,
    -30, -30, -18, -40, -40,
    -30, -30, -30, -30, -30,
    -30, -30, -30, -25, -25,
    -30, -30, -30, -20, -20,
    -30, -30, -30, -20, -20,
};
static const torque_corr_grid_t kCorrGrid5 = {
    .angle_centi_deg = kCorr5Ang, .len_cm = kCorr5Len,
    .delta_centi_t = kCorr5Delta, .n_ang = 5, .n_len = 6,
};

static int32_t five_residual(int32_t length, int32_t angle)
{
    int32_t corr = torque_grid_delta(&kCorrGrid5, length, angle);
    /* Match the executed Muse expression: below 25 degrees, independent of length. */
    if (angle < 2500) corr -= 25 * (2500 - (angle > 0 ? angle : 0)) / 2500; /* 负角度不外推残差 */
    return corr;
}

/* 六节空钩/自重残差修正 (2026-12-30, 未上车验证, 非保护定版):
 * 依据: 上午六节47带载+5空钩、下午空钩报文(中位0.47t, 全伸39.91m/51.8deg
 * 恒0.67t)及照片(8.8m/20.9deg显0.9t、40.3deg显0.4t、76deg显1.6t)。
 * 臂自重模型臂重写死4.809t且CG封顶33.76m, 低/高角度与长臂少扣。
 * 修正(0.01t, 负值): 基础-12 + 低角度(<35deg)至-30 + 高角度(>65deg)
 * 至-20 + 长臂(>28m)至-15, 总量封顶-40防带载低报。
 * 离线: 带载RMSE 0.239->0.163t, 均值+0.187->+0.042t; 空钩RMSE
 * 0.552->0.428t(76deg极端点仍偏高, 力臂近零不靠此修正)。 */
static int32_t six_residual(int32_t length, int32_t angle)
{
    int32_t corr = 20; /* 2026-12-30下午空钩仍偏大, 基础12->20, 封顶40不变防带载低报 */
    if (angle < 3500) {
        int32_t a = angle > 0 ? angle : 0;
        corr += 30 * (3500 - a) / 3500;
    }
    if (angle > 6500) {
        int32_t over = angle - 6500;
        if (over > 1500) over = 1500;
        corr += 20 * over / 1500;
    }
    if (length > 2800) {
        int32_t over = length - 2800;
        if (over > 1200) over = 1200;
        corr += 15 * over / 1200;
    }
    if (corr > 40) corr = 40;
    return -corr;
}

static const torque_rated_table_t kRatedTable = {
    .len_cm = kRatedLenCm, .amp_cm = kRatedAmpCm,
    .rated_centi_t = kRatedCentiT, .n_len = 6, .n_amp = 22,
};
static const torque_rated_table_t kRatedTable6 = {
    .len_cm = kRatedLen6Cm, .amp_cm = kRatedAmp6Cm,
    .rated_centi_t = kRated6CentiT, .n_len = 6, .n_amp = 24,
};
_Static_assert(sizeof(kRatedCentiT) / sizeof(kRatedCentiT[0]) ==
               (sizeof(kRatedLenCm) / sizeof(kRatedLenCm[0])) *
               (sizeof(kRatedAmpCm) / sizeof(kRatedAmpCm[0])), "five-section table size");
_Static_assert(sizeof(kRated6CentiT) / sizeof(kRated6CentiT[0]) ==
               (sizeof(kRatedLen6Cm) / sizeof(kRatedLen6Cm[0])) *
               (sizeof(kRatedAmp6Cm) / sizeof(kRatedAmp6Cm[0])), "six-section table size");
_Static_assert(sizeof(kCorrDelta) / sizeof(kCorrDelta[0]) ==
               (sizeof(kCorrLen) / sizeof(kCorrLen[0])) *
               (sizeof(kCorrAng) / sizeof(kCorrAng[0])), "legacy correction size");
_Static_assert(sizeof(kCorr5Delta) / sizeof(kCorr5Delta[0]) ==
               (sizeof(kCorr5Len) / sizeof(kCorr5Len[0])) *
               (sizeof(kCorr5Ang) / sizeof(kCorr5Ang[0])), "five-section correction size");
/* 力臂 l=AB·sin∠ABC：BC 由 C 点坐标推算（假定 C 相对铰点 A：
 * 前180cm、下80cm，AC=197cm（C/E 推算）；待卷尺实测后改这两个数）。
 * AB=490cm。定点：坐标 cm，sin 由叉积/边长得。 */
static int32_t cylinder_lever(int32_t ang_cdeg, int32_t ab, int32_t cx, int32_t cy)
{
    /* B 点：A + AB·(cosθ,sinθ)，用 torque 几何函数取 cm 分量 */
    int32_t bx = torque_amplitude_cm(ab, ang_cdeg, 0);
    int32_t by = torque_height_cm(ab, ang_cdeg, 0);
    int32_t dx = bx - cx, dy = by - cy;
    /* BC 长（cm）整数开方 */
    int64_t bc2 = (int64_t)dx * dx + (int64_t)dy * dy;
    int32_t bc = 0; while ((int64_t)(bc + 1) * (bc + 1) <= bc2) bc++;
    if (bc <= 0) return 0;
    /* l = |AB × AC| / BC（叉积面积法），AB 向量=(bx,by)，AC=(cx,cy) */
    int64_t cross = (int64_t)bx * cy - (int64_t)by * cx;
    if (cross < 0) cross = -cross;
    return (int32_t)(cross * 10 / bc); /* cm→mm */
}
static int32_t lever_jtc12(int32_t ang_cdeg)
{
    return cylinder_lever(ang_cdeg, 490, 180, -80);
}

/* D力臂(诊断专用): B点沿臂490cm、垂臂向下偏移D=385mm, 即
 * B = 490*(cos,sin) + 38.5*(sin,-cos) cm; C相对A前180cm、下80cm。
 * 坐标mm定点。离线核对力臂15/30/45/60/75deg =
 * 1577/1872/1969/1923/1776mm, 与原厂反推一致; 相对现行力臂
 * -6.8%/-2.5%/+0.1%/+1.9%/+3.5%。D为结构表值, 实物未核,
 * 只进诊断并行通道, 现行lever_jtc12一字不动。 */
static int32_t lever_jtc12_d(int32_t ang_cdeg)
{
    /* 385作cm代入几何函数, 返回数值即385mm的sin/cos分量(mm) */
    int32_t bx = torque_amplitude_cm(490, ang_cdeg, 0) * 10
               + torque_height_cm(385, ang_cdeg, 0);
    int32_t by = torque_height_cm(490, ang_cdeg, 0) * 10
               - torque_amplitude_cm(385, ang_cdeg, 0);
    int32_t dx = bx - 1800, dy = by + 800; /* C=(1800,-800)mm */
    int64_t bc2 = (int64_t)dx * dx + (int64_t)dy * dy;
    int32_t bc = 0; while ((int64_t)(bc + 1) * (bc + 1) <= bc2) bc++;
    if (bc <= 0) return 0;
    int64_t cross = (int64_t)bx * (-800) - (int64_t)by * 1800;
    if (cross < 0) cross = -cross;
    return (int32_t)(cross / bc); /* mm */
}

/* 臂自重力矩 M_boom=臂重×CG_X·cosθ（0.01t·m）；臂重暂用基本臂
 * JTC12H6C-1 4.809t，CG_X 按五臂表插值（cm）。伸长总重原表空白，近似。 */
static int32_t boom_jtc12(int32_t len_cm, int32_t ang_cdeg)
{
    static const int32_t cg_len[6] = {880, 1379, 1878, 2378, 2877, 3376};
    static const int32_t cg_x[6] = {447, 641, 832, 1020, 1206, 1390}; /* 2026-12-10 结构表五节 CG_X */
    int32_t cg = cg_x[5];
    if (len_cm <= cg_len[0]) cg = cg_x[0];
    else for (int i = 0; i < 5; i++) {
        if (len_cm <= cg_len[i + 1]) {
            cg = cg_x[i] + (cg_x[i + 1] - cg_x[i]) * (len_cm - cg_len[i])
                 / (cg_len[i + 1] - cg_len[i]);
            break;
        }
    }
    int32_t cg_horiz_cm = torque_amplitude_cm(cg, ang_cdeg, 0);
    return (int32_t)(4809LL * cg_horiz_cm / 1000); /* 基本臂重 4.809t，结构表 */ /* 0.01t × cm /1000 = 0.01t·m */
}
static uint8_t  g_fault = 0;              /* 0x2D8 byte0（屏位定义: bit0超载 bit2过卷 bit7强制） */
static uint8_t  g_fault_b2 = 0;           /* 0x2D8 byte2（屏位定义: 压力1/2故障2位编码, 1=断线） */
static uint8_t  g_io_b5 = 0;              /* 0x1F8 byte5 DI位: bit0副钩过卷信号（正常态高） */
static uint8_t  g_io_b0 = 0x80u;          /* 0x1F8 byte0：bit7=1（基线常量），bit0=主令输入 */
static uint8_t  g_io_b4 = 0u;            /* 0x1F8 byte4 DI位：bit0主令 bit1强制 bit2超载解除 bit4模式 */
static uint8_t  g_io_b2 = 0x08u;         /* 0x1F8 byte2：原厂基线常量（标定报文 81 00 08 00 47 01 00 05） */
static uint8_t  g_force_on = 0;          /* J1-7 强制开关状态 */

/* 真实毫秒计时（2026-12-09）：旧版主循环每轮只 ms+=5，轮内工作
   约1.15ms没计入，708实测1.23s、PDO 120ms。SysTick中断版台架
   出现喂198后挂死（向量表仅16项，开总中断风险大），改用DWT
   周期计数器轮询计时：不开任何中断，16MHz下16000周期=1ms。
   CYCCNT 32位约268秒回绕，不能直接 (now-base)/16000 当毫秒
   （回绕瞬间 ms 跳回0，ms-last 无符号差变巨大，误触发192/主机
   超时切阀）；改增量累加：每轮取周期增量累进毫秒计数，单调
   不回跳。主循环约6ms一轮，远小于268秒回绕周期，增量无歧义。
   SysTick仅作delay_us基准。 */
#define DWT_CYCCNT REG32(0xE0001004u)
static uint32_t g_cyc_last = 0;   /* 上次 ms_now 的 CYCCNT */
static uint32_t g_cyc_rem  = 0;   /* 不足1ms的周期余数 */
static uint32_t g_ms_acc   = 0;   /* 单调毫秒计数 */
static uint32_t ms_now(void)
{
    uint32_t now = DWT_CYCCNT;
    uint32_t total = g_cyc_rem + (now - g_cyc_last);
    g_cyc_last = now;
    g_ms_acc += total / 16000u;
    g_cyc_rem = total % 16000u;
    return g_ms_acc;
}
static void delay_ms(uint32_t ms)
{
    uint32_t start = DWT_CYCCNT;
    while ((DWT_CYCCNT - start) < ms * 16000u) { }
}
static void delay_us(uint32_t us)
{
    if (us >= 1000u) { delay_ms(us / 1000u); us %= 1000u; if (us == 0) return; }
    uint32_t need = us * 16u;             /* 16MHz: 16 cycles/us */
    uint32_t start = STK_VAL;             /* 15999..0 递减 */
    for (;;) {
        uint32_t now = STK_VAL;
        uint32_t elapsed = (start >= now) ? (start - now)
                                          : (start + 16000u - now);
        if (elapsed >= need) break;
    }
}

/* 时钟归一化：Bootloader 跳转时可能留下 PLL 高速时钟树（原厂运行频率），
   本固件的 SysTick/CAN/ADC 时序常数全部按 HSI 16MHz 基准。上电先切回
   HSI 并关 PLL、清 APB 预分频，保证时序与常数一致（带超时，不挂死）。 */
#define RCC_CR   REG32(0x40023800u)
#define RCC_CFGR REG32(0x40023808u)
static void clock_force_hsi16(void)
{
    uint32_t guard = 100000u;
    RCC_CR |= (1u << 0);                                  /* HSION */
    while ((RCC_CR & (1u << 1)) == 0 && guard--) { }      /* 等 HSIRDY */
    RCC_CFGR &= ~3u;                                      /* SW = HSI */
    guard = 100000u;
    while ((RCC_CFGR & (3u << 2)) != 0 && guard--) { }    /* 等 SWS = HSI */
    RCC_CR &= ~(1u << 24);                                /* 关 PLL */
    RCC_CFGR &= ~((7u << 10) | (7u << 13));               /* APB1/APB2 不分频 */
}

static int pushrod_pin(uint32_t base, uint8_t pin)
{
    return base == GPIOA_BASE && (pin == 9u || pin == 10u);
}

/* Also clear any output/alternate mode inherited on application entry. */
static void pushrod_inputs(volatile uint32_t *mode, volatile uint32_t *pull)
{
    const uint32_t mask = (3u << 18) | (3u << 20);
    *pull = (*pull & ~mask) | (2u << 18) | (2u << 20);
    *mode &= ~mask;
}

static void gpio_output(uint32_t base, uint8_t pin)
{
    if (pushrod_pin(base, pin)) return;
    uint32_t v = MODER(base);
    v &= ~(3u << (pin * 2u));
    v |=  (1u << (pin * 2u));
    MODER(base) = v;
}
static void gpio_analog(uint32_t base, uint8_t pin)
{
    uint32_t v = MODER(base);
    v |= (3u << (pin * 2u));
    MODER(base) = v;
}

static void pin_write(const Pin *p, int on)
{
    if (pushrod_pin(p->base, p->pin)) return;
    BSRR(p->base) = on ? (1u << p->pin) : (1u << (p->pin + 16u));
}
/* 仅 DO 置低，PA9/PA10 由 pin_write 排除。 */
static void all_outputs_low(void)
{
    for (unsigned i = 0; i < PIN_COUNT; i++) pin_write(&kPins[i], 0);
}

static void mux_select(uint8_t slot)
{
    uint32_t odr = ODR(GPIOE_BASE);
    odr &= ~(7u << 12);
    odr |= ((uint32_t)kMuxCode[slot] << 12);
    ODR(GPIOE_BASE) = odr;
}

static void adc_init(void)
{
    ADC_CCR &= ~(3u << 16);  /* ADCPRE /2 -> ADCCLK 8MHz */
    const uint32_t adcs[3] = {ADC1_BASE, ADC2_BASE, ADC3_BASE};
    for (int i = 0; i < 3; i++) {
        uint32_t b = adcs[i];
        ADC_SMPR1(b) = 0xFFFFFFFFu;  /* 通道10-17 采样=480周期(码7) 拉满，排除高阻前端采样不足 */
        ADC_SMPR2(b) = 0xFFFFFFFFu;  /* 通道0-9 同上 */
        ADC_SQR1(b) = 0;             /* 序列长度 1 */
        ADC_CR2(b) |= 1u;            /* ADON */
    }
}

static uint16_t adc_checked(uint32_t base, uint8_t ch, int *valid)
{
    /* 每通道连转两次、弃第一次：消除通道切换后的采样电容残留（鬼影） */
    uint16_t v = 0;
    for (int k = 0; k < 2; k++) {
        uint32_t guard = WAIT_LIMIT;
        ADC_SQR3(base) = ch;
        ADC_CR2(base) |= (1u << 30);  /* SWSTART */
        while ((ADC_SR(base) & (1u << 1)) == 0) {  /* EOC */
            if (--guard == 0) { *valid = 0; return 0; }
        }
        v = (uint16_t)(ADC_DR(base) & 0xFFFu);
    }
    return v;
}

static uint16_t adc_read(uint32_t base, uint8_t ch)
{
    int valid = 1;
    return adc_checked(base, ch, &valid);
}

static void can_init_250k(void)
{
    /* PD0/PD1 -> AF9 */
    uint32_t v = MODER(GPIOD_BASE);
    v &= ~((3u << 0) | (3u << 2));
    v |= ((2u << 0) | (2u << 2));
    MODER(GPIOD_BASE) = v;
    AFRL(GPIOD_BASE) = (AFRL(GPIOD_BASE) & ~0xFFu) | 0x99u;
    RCC_APB1ENR |= (1u << 25);  /* CAN1 时钟 */
    uint32_t guard;
    /* 按 HAL 顺序：先退出睡眠（清 SLEEP、等 SLAK 清零），
       再请求初始化（置 INRQ、等 INAK）——超时只放弃等待，不挂死 */
    CAN_MCR &= ~(1u << 1);  /* 清 SLEEP */
    guard = WAIT_LIMIT;
    while ((CAN_MSR & (1u << 1)) != 0 && guard--) { }  /* SLAK */
    CAN_MCR |= 1u;  /* INRQ 进初始化 */
    guard = WAIT_LIMIT;
    while ((CAN_MSR & 1u) == 0 && guard--) { }  /* INAK */
    CAN_BTR = (3u << 24) | (1u << 20) | (12u << 16) | (3u);  /* SJW1,BS2=2,BS1=13,BRP=4 */
    /* 过滤器 0：全接收（仅为让控制器处于正常收发状态） */
    CAN_FMR |= 1u;
    CAN_FM1R &= ~1u;      /* 掩码模式 */
    CAN_FS1R |= 1u;       /* 32 位 */
    CAN_FFA1R &= ~1u;     /* FIFO0 */
    CAN_F0R1 = 0; CAN_F0R2 = 0;
    CAN_FA1R |= 1u;
    CAN_FMR &= ~1u;
    CAN_MCR &= ~1u;  /* 退出初始化 */
    guard = WAIT_LIMIT;
    while ((CAN_MSR & 1u) != 0 && guard--) { }  /* INAK 清零 */
}

static int can_send(uint16_t id, const uint8_t d[8])
{
#ifdef CAL_TEST
    extern int cal_test_send(uint16_t id, const uint8_t d[8]);
    return cal_test_send(id, d);
#else
    uint32_t guard = WAIT_LIMIT;
    while ((CAN_TSR & (1u << 26)) == 0) {  /* 等邮箱0空 TME0 */
        if (--guard == 0) return 0;
    }
    CAN_TDL0R = (uint32_t)d[0] | ((uint32_t)d[1] << 8) |
                ((uint32_t)d[2] << 16) | ((uint32_t)d[3] << 24);
    CAN_TDH0R = (uint32_t)d[4] | ((uint32_t)d[5] << 8) |
                ((uint32_t)d[6] << 16) | ((uint32_t)d[7] << 24);
    CAN_TDT0R = 8u;  /* DLC=8 */
    CAN_TI0R = ((uint32_t)id << 21);
    CAN_TI0R |= 1u;  /* TXRQ */
    return 1;
#endif
}

/* 本机 ADC 按台架五点电流标定，单位为 0.01MPa。 */
static uint16_t pressure_001mpa(uint16_t raw, const uint16_t cal[5])
{
    if (raw <= cal[0]) return 0;
    if (raw >= cal[4]) return P_MPA_MAX_001;
    unsigned i = 0;
    while (i < 3 && raw > cal[i + 1]) i++;
    uint32_t ma = kPCalMa001[i] +
        (uint32_t)(raw - cal[i]) * (kPCalMa001[i + 1] - kPCalMa001[i]) /
        (cal[i + 1] - cal[i]);
    uint32_t p = (ma - 400u) * P_MPA_MAX_001 / 1600u;
    return (uint16_t)(p > P_MPA_MAX_001 ? P_MPA_MAX_001 : p);
}

static int pressure_raw_valid(uint16_t raw)
{
    return raw > P_RAW_OPEN && raw <= P_RAW_MAX;
}

/* 台架压力按六节实吊配对关系对齐厂家压力。低压段沿用 Muse 的平滑处理。
 * 五节加载斜率仍需本车实吊核对。 */
static uint16_t pressure_p1_factory(uint16_t local_p)
{
    int32_t p = (int32_t)((uint32_t)local_p * 6049u / 1000u) - 917;
    if (p < 200) p = p / 2 + 100;
    if (p < 0) return 0;
    if (p > (int32_t)P_MPA_MAX_001) return P_MPA_MAX_001;
    return (uint16_t)p;
}

/* Direction compensation is independent of the display filter. Keep the last
 * direction at rest, including during a K/C commit. Never carry it across arms.
 *
 * 2026-12-30 方向状态机（Codex 回放参数）：旧判法逐帧角度差 >0.05° 就翻转
 * 落幅补偿 +0.35t，静止时角度抖动（峰峰约 0.22°）误判起/落幅，30 秒内
 * 补偿变 99 次、重量跳 280kg。新判法“有证据才切换”：
 *   - 最近 3 个有效角度的因果中值，与 1.0 秒前中值作差（趋势窗）；
 *   - 死区 0.30°：差 >= +0.30° 为起幅候选，<= -0.30° 为落幅候选，
 *     死区内无新方向证据，保持已确认补偿（停稳不翻转）；
 *   - 连续 3 个新鲜、同号、过死区的趋势窗才确认切换，中断清计数，
 *     反向从 1 重计；同一角度帧不重复计数；
 *   - 补偿量 +0.35t 与爬升步长 0.05t/周期不变，只改方向判定。
 * 上电、切臂、切车型、输入故障/超时均清除方向状态，不继承旧工况。 */
#define DIR_TREND_MS       1000u  /* 趋势窗：与 1.0 秒前中值作差 */
#define DIR_TREND_MAX_MS   1300u  /* 参考中值最旧允许年龄，超了不算证据 */
#define DIR_DEADBAND_CDEG  30     /* 死区 0.30°，单位 0.01° */
#define DIR_CONFIRM_N      3u     /* 连续同号候选确认次数 */
#define DIR_GAP_MAX_MS     350u   /* 角度帧间隔超此值视为中断，清历史/计数 */
#define DIR_HIST_N         160u   /* 中值环形历史（10ms 帧率下仍够 1 秒窗） */
#define DIR_COMP_CENTI_T   35     /* 落幅补偿 +0.35t，不变 */
#define DIR_RAMP_CENTI_T   5      /* 爬升步长 0.05t/周期，不变 */

static int32_t median3(int32_t a, int32_t b, int32_t c);

static struct {
    int32_t value, target;              /* 当前补偿 / 目标补偿，0.01t */
    uint8_t section;                    /* 0=未确认（上电/清状态后） */
    int32_t raw[3];                     /* 最近 3 个有效角度，0.01° */
    uint8_t raw_count, raw_next;
    struct { uint32_t ms; int32_t med; } hist[DIR_HIST_N];
    uint8_t hist_head, hist_count;      /* head 为下一次写入位置 */
    int8_t confirm_sign;                /* +1 起幅候选 / -1 落幅候选 / 0 无 */
    uint8_t confirm_count;
    uint32_t last_sample_ms;
    uint8_t have_sample;
} direction;

static void direction_reset(void)
{
    direction.value = direction.target = 0;
    direction.section = 0;
    direction.raw_count = direction.raw_next = 0;
    direction.hist_head = direction.hist_count = 0;
    direction.confirm_sign = 0;
    direction.confirm_count = 0;
    direction.have_sample = 0;
}

/* 喂一个新鲜角度样本（sample_ms 为该角度帧到达时刻）。无新证据时
 * target 保持不变，即停稳保持已确认补偿，重量其余部分照常实时算。 */
static void direction_sample(int32_t angle, uint32_t sample_ms)
{
    if (direction.have_sample) {
        uint32_t gap = sample_ms - direction.last_sample_ms;
        if (gap == 0) return;           /* 同一帧不重复计数 */
        if (gap > DIR_GAP_MAX_MS) {     /* 中断：趋势窗作废，重新积累 */
            direction.raw_count = direction.raw_next = 0;
            direction.hist_head = direction.hist_count = 0;
            direction.confirm_sign = 0;
            direction.confirm_count = 0;
        }
    }
    direction.last_sample_ms = sample_ms;
    direction.have_sample = 1;

    direction.raw[direction.raw_next] = angle;
    direction.raw_next = (uint8_t)((direction.raw_next + 1u) % 3u);
    if (direction.raw_count < 3u) ++direction.raw_count;
    if (direction.raw_count < 3u) return;
    int32_t med = median3(direction.raw[0], direction.raw[1], direction.raw[2]);

    /* 找年龄 >=1.0 秒且最接近 1.0 秒的历史中值作参考（写入本样本之前找）。 */
    int32_t ref = 0;
    int32_t ref_age = 0;
    int have_ref = 0;
    for (uint8_t i = 0; i < direction.hist_count; i++) {
        uint8_t idx = (uint8_t)((direction.hist_head + DIR_HIST_N - 1u - i) % DIR_HIST_N);
        int32_t age = (int32_t)(sample_ms - direction.hist[idx].ms);
        if (age >= (int32_t)DIR_TREND_MS && age <= (int32_t)DIR_TREND_MAX_MS &&
            (!have_ref || age < ref_age)) {
            ref = direction.hist[idx].med;
            ref_age = age;
            have_ref = 1;
        }
    }
    direction.hist[direction.hist_head].ms = sample_ms;
    direction.hist[direction.hist_head].med = med;
    direction.hist_head = (uint8_t)((direction.hist_head + 1u) % DIR_HIST_N);
    if (direction.hist_count < DIR_HIST_N) ++direction.hist_count;

    if (!have_ref) {                    /* 历史不足 1 秒，无证据 */
        direction.confirm_sign = 0;
        direction.confirm_count = 0;
        return;
    }
    int32_t delta = med - ref;
    int8_t candidate = delta >= DIR_DEADBAND_CDEG ? 1 :
                       delta <= -DIR_DEADBAND_CDEG ? -1 : 0;
    if (candidate == 0) {               /* 死区内：无新证据，保持补偿 */
        direction.confirm_sign = 0;
        direction.confirm_count = 0;
        return;
    }
    if (candidate == direction.confirm_sign) {
        if (direction.confirm_count < DIR_CONFIRM_N) ++direction.confirm_count;
    } else {
        direction.confirm_sign = candidate;
        direction.confirm_count = 1;
    }
    if (direction.confirm_count >= DIR_CONFIRM_N)
        direction.target = candidate < 0 ? DIR_COMP_CENTI_T : 0;
}

static int32_t direction_correction(uint8_t section, int32_t angle,
                                    uint32_t sample_ms)
{
    if (direction.section != section) {
        direction_reset();              /* 上电/切臂：清方向状态 */
        direction.section = section;
    }
    direction_sample(angle, sample_ms);
    if (direction.value < direction.target) {
        direction.value += DIR_RAMP_CENTI_T;
        if (direction.value > direction.target) direction.value = direction.target;
    } else if (direction.value > direction.target) {
        direction.value -= DIR_RAMP_CENTI_T;
        if (direction.value < direction.target) direction.value = direction.target;
    }
    return direction.value;
}

/* ---- 心跳帧 0x708：[status, com, hw_id]，1000ms 周期，各态都发 ----
 * INIT 态只发一次 [0x00]，STOP 态只发一次 [0x04]（手册：回复一次后总线关闭）。 */
static void send_heartbeat(uint8_t status)
{
    /* 屏把byte1当busData, 为0判总线通讯故障; 实车屏不发0x718,
       原厂操作态发05 01 03, 故操作态byte1恒1。 */
    uint8_t d[8] = {status, (status == NMT_OPER || g_com_ok) ? 1u : 0u,
                    0x03u, 0, 0, 0, 0, 0};
    (void)can_send(ID_NODE_HB, d);
}

/* Muse 重量显示滤波：三点中值，±0.05 t 死区，步长为差值的 1/8。
 * 预警等级上升时仍保留下方越级保护，不让显示平滑延后报警。 */
typedef struct {
    int32_t raw_hist[3];
    int32_t corr_hist[3];
    int32_t raw_filtered;
    int32_t corr_filtered;
    uint8_t next;
    uint8_t initialized;
} torque_display_filter_t;

static torque_display_filter_t g_torque_filter;

static int32_t median3(int32_t a, int32_t b, int32_t c)
{
    if (a > b) { int32_t t = a; a = b; b = t; }
    if (b > c) { int32_t t = b; b = c; c = t; }
    if (a > b) { int32_t t = a; a = b; b = t; }
    return b;
}

static int32_t smooth_weight(int32_t current, int32_t target)
{
    int32_t delta = target - current;
    if (delta >= -5 && delta <= 5) return current;
    int32_t step = delta / 8;
    if (step == 0) step = delta > 0 ? 1 : -1;
    return current + step;
}

static void torque_filter_reset(void)
{
    g_torque_filter.initialized = 0;
    g_torque_filter.next = 0;
}

/* 每路只保存最近 16 个连续有效采样。故障后从首个正常值重新开始，
 * 不把坏值填入历史，也不清除另一路正常传感器的数据。 */
#define PRESSURE_WINDOW 16u
typedef struct {
    uint16_t raw[PRESSURE_WINDOW];
    uint32_t sum;
    uint8_t next, count;
} pressure_window_t;

static uint16_t pressure_mean(pressure_window_t *w, uint16_t raw, int reset)
{
    int valid = pressure_raw_valid(raw);
    if (reset || !valid) {
        w->sum = 0;
        w->next = w->count = 0;
    }
    if (!valid) return 0;
    if (w->count == PRESSURE_WINDOW) w->sum -= w->raw[w->next];
    else ++w->count;
    w->raw[w->next] = raw;
    w->sum += raw; /* 最大 16 × 2390 = 38240 */
    w->next = (uint8_t)((w->next + 1u) % PRESSURE_WINDOW);
    return (uint16_t)(w->sum / w->count);
}

/* Passive ADC trace, standard 0x7A4 (ported from Codex f25f955).
 * Each pair is two little-endian 12-bit fields. A sample is di_checked's
 * two-conversion mean, not factory AD. Flags are diagnostic only.
 * A busy mailbox may skip samples. */
static uint8_t adc_trace[8], trace_pending;
static void trace_pair(uint8_t *p, uint16_t a, uint16_t b)
{
    p[0] = (uint8_t)a;
    p[1] = (uint8_t)((a >> 8) | (b << 4));
    p[2] = (uint8_t)(b >> 4);
}

static void trace_sample(uint16_t a, uint16_t b, int ok1, int ok2)
{
    static uint8_t seq, clean;
    if (!ok1 || !ok2 || g_p1_sample_fault || g_p2_sample_fault) clean = 0;
    else if (clean < PRESSURE_WINDOW) ++clean;
    adc_trace[0] = g_sec_state == 5 ? 0xd5 : g_sec_state == 3 ? 0xd6 : 0xd0;
    adc_trace[1] = (seq++ & 31u) | ((!ok1 || g_p1_sample_fault) ? 32u : 0u)
        | ((!ok2 || g_p2_sample_fault) ? 64u : 0u)
        | ((g_pressure_ready && clean == PRESSURE_WINDOW) ? 128u : 0u);
    trace_pair(adc_trace + 2, a, b);
    trace_pair(adc_trace + 5, g_p1_raw, g_p2_raw);
    trace_pending = 1;
}

static void pressure_update(uint16_t r1, uint16_t r2)
{
    static pressure_window_t p1, p2;
    static uint8_t previous_section;
    int changed = previous_section != g_sec_state;
    previous_section = g_sec_state;
    g_p1_raw = pressure_mean(&p1, r1, changed);
    g_p2_raw = pressure_mean(&p2, r2, changed);
    /* 有效原始值均大于 16，均值为 0 只会是当次采样故障。 */
    g_p1_sample_fault = (g_p1_raw == 0);
    g_p2_sample_fault = (g_p2_raw == 0);
    g_pressure_ready = p1.count == PRESSURE_WINDOW && p2.count == PRESSURE_WINDOW;
    if (changed || g_p1_sample_fault || g_p2_sample_fault) {
        direction_reset();
        if (changed) cal_reset();
        else cal_invalidate_sample();
        /* 两次 PDO 之间也可能已切臂或发生过短暂故障。 */
        torque_filter_reset();
        g_torque_ok = 0;
    }
    g_p1_001mpa = g_p1_sample_fault ? 0 :
        pressure_p1_factory(pressure_001mpa(g_p1_raw, kP1CalRaw));
    g_p2_001mpa = g_p2_sample_fault ? 0 : (uint16_t)(
        (uint32_t)pressure_001mpa(g_p2_raw, kP2CalRaw) * 160u / 1000u);
    /* 故障时不把无效压力反算成正常的零压 AD。 */
    g_p1_factory_ad = g_p1_sample_fault ? 0 : pressure_factory_ad(g_p1_001mpa);
    g_p2_factory_ad = g_p2_sample_fault ? 0 : pressure_factory_ad(g_p2_001mpa);
}

static void torque_filter_apply(torque_out_t *out)
{
    if (!g_torque_filter.initialized) {
        for (int i = 0; i < 3; i++) {
            g_torque_filter.raw_hist[i] = out->weight_centi_t;
            g_torque_filter.corr_hist[i] = out->weight_corr_centi_t;
        }
        g_torque_filter.raw_filtered = out->weight_centi_t;
        g_torque_filter.corr_filtered = out->weight_corr_centi_t;
        g_torque_filter.next = 0;
        g_torque_filter.initialized = 1;
    } else {
        g_torque_filter.raw_hist[g_torque_filter.next] = out->weight_centi_t;
        g_torque_filter.corr_hist[g_torque_filter.next] = out->weight_corr_centi_t;
        g_torque_filter.next = (uint8_t)((g_torque_filter.next + 1u) % 3u);
        int32_t raw_med = median3(g_torque_filter.raw_hist[0],
                                  g_torque_filter.raw_hist[1],
                                  g_torque_filter.raw_hist[2]);
        int32_t corr_med = median3(g_torque_filter.corr_hist[0],
                                   g_torque_filter.corr_hist[1],
                                   g_torque_filter.corr_hist[2]);
        g_torque_filter.raw_filtered = smooth_weight(g_torque_filter.raw_filtered,
                                                      raw_med);
        g_torque_filter.corr_filtered = smooth_weight(g_torque_filter.corr_filtered,
                                                       corr_med);
    }

    /* 先算滤波候选，避免下降过程的历史低值把反弹到阈值的本帧压回低一档。
     * 仅当显示会降低本次预警/报警等级时放行瞬时值，档内继续防抖。 */
    if (out->rated_valid && out->pct_x100 >= TORQUE_WARN_PCT) {
        uint32_t filtered = torque_pct_x100(g_torque_filter.corr_filtered, out->rated_centi_t);
        if (torque_level(filtered) < torque_level(out->pct_x100)) {
            g_torque_filter.raw_filtered = out->weight_centi_t;
            g_torque_filter.corr_filtered = out->weight_corr_centi_t;
        }
    }
    out->weight_centi_t = g_torque_filter.raw_filtered;
    out->weight_corr_centi_t = g_torque_filter.corr_filtered;
    if (out->rated_valid) {
        out->pct_x100 = torque_pct_x100(out->weight_corr_centi_t,
                                        out->rated_centi_t);
        out->level = torque_level(out->pct_x100);
    }
}

static uint32_t calibration_inhibits(uint32_t now)
{
    if (g_nmt_state != NMT_OPER || !g_pressure_ready || !g_torque_ok ||
        direction.section != g_sec_state || !g_torque.rated_valid ||
        g_torque.pct_x100 >= TORQUE_WARN_PCT || (g_fault & ~0x80u) ||
        g_fault_b2 || g_over_hoist_main || g_over_hoist_aux ||
        !g_len_seen || !g_ang_seen ||
        (uint32_t)(now - g_len_last_ms) > TORQUE_INPUT_TIMEOUT_MS ||
        (uint32_t)(now - g_ang_last_ms) > TORQUE_INPUT_TIMEOUT_MS)
        return CAL_BLOCKED;
    /* Still reject calibration and coefficient writes for either condition. */
    return ((g_force_on || (g_fault & 0x80u)) ? CAL_FORCE : 0u) |
           (direction.value != direction.target ? CAL_DIRECTION : 0u);
}

/* 工况额定约束 (2026-12-31 用户要求加上): 此前 g_duty 只存不用,
 * 屏上切大小钩/倍率/支腿后额定/载荷率不变 (实车基本臂恒显12.0t)。
 * 编码与安卓 MainActivity 一致: g_duty 低字节=SDO byte4
 * (bit0-2 钩: 0大钩/1小钩/2副臂, bit3-7 倍率), 次字节=byte5
 * (bit0-1 支腿: 0全伸/1半伸/2未伸)。
 * 规则 (2026-12-10 用户确认的保守封顶): 额定=min(性能表,
 * 倍率x单绳2.85t); 小钩/副臂再封顶2.85t (屏切小钩/副臂时倍率
 * 本就置1, 此处不依赖屏)。单绳2.85t写死, 标定页手填不下发。
 * 支腿: 现有性能表只有全伸表, 半伸/未伸无厂家表, 不编造降额
 * 系数, 额定置无效 (显0+超载故障位报警+标定锁存), 拿到半伸
 * 性能表后再接表。未知钩值/倍率0同样置无效, 不装正常。
 * 只约束额定/百分比/等级/报警, 重量计算不变; 超载切断仍未启用。 */
#define SINGLE_ROPE_CENTI_T 285 /* 单绳额定2.85t, 0.01t */
static void duty_rated_apply(torque_out_t *out)
{
    uint32_t hook = g_duty & 0x07u;
    uint32_t mag = (g_duty >> 3) & 0x1Fu;
    uint32_t leg = (g_duty >> 8) & 0x03u;
    if (leg != 0u || hook > 2u || mag == 0u) {
        out->rated_centi_t = 0;
        out->rated_valid = 0;
        out->pct_x100 = 0;
        out->level = TORQUE_LVL_ALARM;
        return;
    }
    if (!out->rated_valid) return;
    int32_t cap = (int32_t)mag * SINGLE_ROPE_CENTI_T;
    if (hook != 0u && cap > SINGLE_ROPE_CENTI_T) cap = SINGLE_ROPE_CENTI_T;
    if (out->rated_centi_t > cap) out->rated_centi_t = cap;
}

static void torque_update(uint32_t now_ms)
{
    /* 五节、六节分别使用独立重量标定；切换态不输出力矩。切断继续关闭。 */
    /* R 偏距随臂长：厂家19点 R-L·cosθ = -2.14+0.061L (m) */
    kTorqueCal.hinge_d_cm = -214 + g_amp_corr_cm + (int32_t)((int64_t)g_len_cm * 0 / 1000); /* 2026-12-29四点实测铰点偏移约-1.18m恒定 */ /* -2.14+0.061L(m); 原/10000少除10,R少报约1m致额定跌破表下限变0 */
    kTorqueCal5.hinge_d_cm = kTorqueCal.hinge_d_cm;
    int is_six = (g_sec_state == 0x03u);
    int is_five = (g_sec_state == 0x05u);
    const torque_cal_t *torque_cal = is_six ? &kTorqueCal : &kTorqueCal5;
    const torque_rated_table_t *rated_table =
        is_six ? &kRatedTable6 : (is_five ? &kRatedTable : 0);
    /* 负/低角度与超角度限值也照常计算幅度/高度/重量实时显示，不清零
     * （2026-12-30用户要求，实车-1.1°全0）；仅保留臂长物理范围与
     * 角度>=-10°的合理性检查。额定查不到显0但报警（见下）。 */
    int mode_range_ok = g_len_cm >= 860 && g_ang_cdeg >= -1000 &&
        ((is_six && g_len_cm <= 4000) ||
         (is_five && g_len_cm <= 3380));
    int inputs_fresh = g_len_seen && g_ang_seen &&
        (uint32_t)(now_ms - g_len_last_ms) <= TORQUE_INPUT_TIMEOUT_MS &&
        (uint32_t)(now_ms - g_ang_last_ms) <= TORQUE_INPUT_TIMEOUT_MS;
    g_torque_ok = mode_range_ok && inputs_fresh && !g_p1_sample_fault && !g_p2_sample_fault &&
        torque_eval(torque_cal, lever_jtc12, boom_jtc12, rated_table,
                    &kCorrGrid, g_p1_001mpa, g_p2_001mpa,
                    g_len_cm, g_ang_cdeg, &g_torque) == TORQUE_OK;
    /* B候选并行计算: 独立torque_out, 结果只写诊断全局, 不碰g_torque。 */
    g_diag_b_ok = 0;
    g_diag_b_p2_001mpa = 0;
    g_diag_d_ok = 0;
    if (mode_range_ok && inputs_fresh && !g_p1_sample_fault && !g_p2_sample_fault) {
        int32_t p2_delta = (int32_t)g_p2_raw - 189;
        int32_t p2_cand = p2_delta <= 0 ? 0 : (p2_delta * 486 + 50) / 100; /* 0.01MPa, 四舍五入 */
        if (p2_cand > 4000) p2_cand = 4000;
        torque_out_t diag_b;
        if (torque_eval(torque_cal, lever_jtc12, boom_jtc12, rated_table,
                        &kCorrGrid, g_p1_001mpa, (uint16_t)p2_cand,
                        g_len_cm, g_ang_cdeg, &diag_b) == TORQUE_OK) {
            g_diag_b_weight_centi_t = diag_b.weight_corr_centi_t;
            g_diag_b_p2_001mpa = (uint16_t)p2_cand;
            g_diag_b_ok = 1;
        }
        /* D力臂诊断: 与B同输入, 仅换lever_jtc12_d, 隔离D效应。 */
        torque_out_t diag_d;
        if (torque_eval(torque_cal, lever_jtc12_d, boom_jtc12, rated_table,
                        &kCorrGrid, g_p1_001mpa, (uint16_t)p2_cand,
                        g_len_cm, g_ang_cdeg, &diag_d) == TORQUE_OK) {
            g_diag_d_weight_centi_t = diag_d.weight_corr_centi_t;
            g_diag_d_ok = 1;
        }
    }
    if (g_torque_ok) {
        if (is_five) g_torque.weight_corr_centi_t += five_residual(g_len_cm, g_ang_cdeg);
        if (is_six) g_torque.weight_corr_centi_t += six_residual(g_len_cm, g_ang_cdeg);
        g_torque.weight_corr_centi_t += direction_correction(g_sec_state, g_ang_cdeg, g_ang_last_ms);
        duty_rated_apply(&g_torque); /* 大小钩/倍率封顶、半伸支腿额定无效, 再算百分比 */
        if (g_torque.rated_valid) {
            g_torque.pct_x100 = torque_pct_x100(g_torque.weight_corr_centi_t,
                                                g_torque.rated_centi_t);
            g_torque.level = torque_level(g_torque.pct_x100);
        }
    }
    /* 额定不清零（2026-12-30用户要求）：重量>5.2t额定照常查表显示，
     * 百分比/等级/超载报警照常计算。 */
    /* 标定锁存同一次计算，避免把两条不同步的滤波曲线拿去拟合。 */
    uint32_t inhibits = calibration_inhibits(now_ms);
    if (!(inhibits & CAL_BLOCKED)) {
        cal_point_t point = {g_len_cm, g_ang_cdeg, g_p1_001mpa, g_p2_001mpa,
            g_p1_factory_ad, g_p2_factory_ad, g_torque.weight_centi_t,
            g_torque.weight_corr_centi_t, g_torque.rated_centi_t, (int32_t)g_torque.pct_x100,
            g_torque.amp_cm, g_torque.height_cm};
        cal_observe(calibration_context(), &point, now_ms, inhibits);
    } else cal_observe(calibration_context(), 0, now_ms, inhibits);
    if (g_torque_ok) torque_filter_apply(&g_torque);
    else {
        direction_reset();
        torque_filter_reset();
    }
}

/* ---- PDO 周期帧（仅操作态发送） ---- */
static void send_pdos(uint32_t now_ms)
{
    uint8_t d[8];
    torque_update(now_ms);
    /* 故障帧与本轮 0x298 使用同一份重量。额定查不到显0但报警，
     * 不按百分比0装正常（2026-12-30用户要求）。 */
    g_fault = (uint8_t)((g_fault & ~1u) | (g_torque_ok &&
                                         (!g_torque.rated_valid ||
                                          g_torque.pct_x100 >= TORQUE_ALARM_PCT)));
    /* 0x198 臂长：bytes0-1 拉线原始值、bytes2-3 臂长 L1（0.01m），同原厂实车格式 */
    d[0] = (uint8_t)(g_len_raw & 0xFFu); d[1] = (uint8_t)(g_len_raw >> 8);
    d[2] = (uint8_t)(g_len_cm & 0xFF); d[3] = (uint8_t)((g_len_cm >> 8) & 0xFF);
    d[4] = 0; d[5] = 0;
    d[6] = 0; d[7] = 0; /* 原厂尾字节恒0; 填L2会让屏工况框显臂长且臂节图标不显示 */
    (void)can_send(ID_PDO_LEN, d);
    /* 0x1A8 角度：bytes0-1 拉线原始值、bytes2-3 角度（0.01°），同原厂实车格式 */
    d[0] = (uint8_t)(g_ang_raw & 0xFFu); d[1] = (uint8_t)(g_ang_raw >> 8);
    d[2] = (uint8_t)(g_ang_cdeg & 0xFF); d[3] = (uint8_t)((g_ang_cdeg >> 8) & 0xFF);
    d[4] = 0; d[5] = 0; d[6] = 0x7Fu; d[7] = 0xF7u; /* 原厂尾字节恒7F F7 */
    (void)can_send(ID_PDO_ANG, d);
    /* 0x1B8 小端：P1 等效 AD、P1 MPa×100、P2 等效 AD、P2 MPa×100。
     * 本机 ADC 当次值及窗口均值见 1C8/2B8 前四字节诊断（兼 0x7A4）。 */
    d[0] = (uint8_t)(g_p1_factory_ad & 0xFFu); d[1] = (uint8_t)(g_p1_factory_ad >> 8);
    d[2] = (uint8_t)(g_p1_001mpa & 0xFFu); d[3] = (uint8_t)(g_p1_001mpa >> 8);
    d[4] = (uint8_t)(g_p2_factory_ad & 0xFFu); d[5] = (uint8_t)(g_p2_factory_ad >> 8);
    d[6] = (uint8_t)(g_p2_001mpa & 0xFFu); d[7] = (uint8_t)(g_p2_001mpa >> 8);
    (void)can_send(ID_PDO_PRES, d);
    /* 0x1F8 IO 状态（upload-3 推断位图；阀位在帧内不可见，见 README） */
    d[0] = g_io_b0; d[1] = 0; d[2] = g_io_b2; d[3] = 0;
    /* 字节7：屏读 bit2=五节/bit1=六节（2026-12-09 重读）；bit0 基线恒1，保留 */
    d[4] = g_io_b4; d[5] = g_io_b5; d[6] = 0;
    d[7] = g_sec_state;
    (void)can_send(ID_PDO_IO, d);
    /* 0x298 吊重：额定/实际/百分比×100/修正前（屏帧格式） */
    if (g_torque_ok) torque_fill_298(d, &g_torque);
    else { d[0]=0;d[1]=0;d[2]=0;d[3]=0;d[4]=0;d[5]=0;d[6]=0;d[7]=0; }
    (void)can_send(ID_PDO_WGT, d);
    /* 0x2A8 幅度/高度（0.01m） */
    if (g_torque_ok) torque_fill_2a8(d, &g_torque);
    else { d[0]=0;d[1]=0;d[2]=0;d[3]=0;d[4]=0;d[5]=0;d[6]=0;d[7]=0; }
    d[4] = 0x9Cu; d[5] = 0x63u; d[6] = 0; d[7] = 0; /* 原厂尾字节恒9C 63 00 00 */
    (void)can_send(ID_PDO_AMP, d);
    /* 0x2D8 故障位图（屏位定义） */
    d[0] = g_fault; d[1] = 0; d[2] = g_fault_b2; d[3] = 0; d[4] = 0; d[5] = 0; d[6] = 0; d[7] = 0;
    (void)can_send(ID_PDO_FLT, d);
    /* 0x2F8 只反映到位 DI，不驱动推杆。 */
    d[0] = (g_sec_state == 0x03u) ? 0xCFu : 0x3Fu; /* 原厂实测: 六节CF, 五节/切换3F */
    d[1] = 0; d[2] = 0; d[3] = 0; d[4] = 0; d[5] = 0; d[6] = 0; d[7] = 0;
    (void)can_send(ID_PDO_SEC, d);
    /* 原厂其余周期帧（56switch.asc实测）: 屏可能以帧齐全判控制器在线/车型UI。
       188/398/498/3B8/4B8/4D8/388/488/3A8/4A8/4C8恒01 00...;
       1C8/1D8风速类00 00 00 00 07 00 01 00; 2B8/2C8燃油温度00 00 00 00 00 63 00 00。 */
    {
        static const uint16_t kFactoryIds[] = {
            0x188u, 0x398u, 0x498u, 0x3B8u, 0x4B8u, 0x4D8u,
            0x388u, 0x488u, 0x3A8u, 0x4A8u, 0x4C8u
        };
        uint8_t e[8] = {1u, 0, 0, 0, 0, 0, 0, 0};
        for (uint32_t i = 0; i < sizeof(kFactoryIds) / sizeof(kFactoryIds[0]); i++)
            (void)can_send(kFactoryIds[i], e);
        /* 诊断塞现成帧空字节（2026-12-31 实车证实 CAN2 网关按 ID 白名单
         * 过滤，0x7A4 到不了屏）：adc_trace 8 字节拆两半，1C8 前四字节
         * （原恒 0）放 tag/序号标志/当次对前两字节，2B8 前四字节（原全 0）
         * 放当次对末字节/均值对三字节；其余字节保持原样。序号未推进
         * （采样停）时 tag 清零，屏端按过期处理，不拿旧样本装新鲜。
         * 0x7A4 仍照发，台架直连 CAN 可用。 */
        {
            static uint8_t last_seq = 0xFFu;
            uint8_t seq = (uint8_t)(adc_trace[1] & 31u);
            int fresh = adc_trace[0] != 0 && seq != last_seq;
            last_seq = seq;
            e[0] = fresh ? adc_trace[0] : 0;
            e[1] = adc_trace[1]; e[2] = adc_trace[2]; e[3] = adc_trace[3];
        }
        e[4] = (uint8_t)(g_p2_factory_ad & 0xFFu); e[5] = (uint8_t)(g_p2_factory_ad >> 8);
        e[6] = (uint8_t)(g_p2_001mpa & 0xFFu); e[7] = (uint8_t)(g_p2_001mpa >> 8);
        (void)can_send(0x1C8u, e); /* 1C8 后四字节同 1B8 的 P2，前四字节诊断 */
        e[0] = 0; e[1] = 0; e[2] = 0; e[3] = 0;
        (void)can_send(0x1D8u, e);
        e[0] = adc_trace[4]; e[1] = adc_trace[5];
        e[2] = adc_trace[6]; e[3] = adc_trace[7];
        e[4] = 0; e[5] = 0; e[6] = 0; e[7] = 0;
        (void)can_send(0x2B8u, e); /* 2B8 前四字节诊断后半 */
        /* B/D诊断塞0x2C8(原全0, 网关可透传)交替发送: 字节0-1诊断重量
         * int16(0.01t, 钳+-300t), 2-3 P2候选压力uint16(0.01MPa),
         * 4=0xB1(B候选,现行力臂)/0xD1(B+D力臂)有效标志, 5=臂节5/6,
         * 6-7现行显示重量int16(对照)。两路各约200ms一帧, 屏端500ms
         * 过期。诊断专用, 不进保护; 接原厂屏时该帧原义可能显示怪值。 */
        {
            static uint8_t diag_turn_d = 0;
            diag_turn_d = !diag_turn_d;
            int32_t bw = diag_turn_d ? g_diag_d_weight_centi_t
                                     : g_diag_b_weight_centi_t;
            int diag_ok = diag_turn_d ? g_diag_d_ok : g_diag_b_ok;
            int32_t aw = g_torque_ok ? g_torque.weight_corr_centi_t : 0;
            if (bw > 30000) bw = 30000; if (bw < -30000) bw = -30000;
            if (aw > 30000) aw = 30000; if (aw < -30000) aw = -30000;
            e[0] = (uint8_t)(bw & 0xFF); e[1] = (uint8_t)((bw >> 8) & 0xFF);
            e[2] = (uint8_t)(g_diag_b_p2_001mpa & 0xFFu);
            e[3] = (uint8_t)(g_diag_b_p2_001mpa >> 8);
            e[4] = diag_turn_d ? (diag_ok ? 0xD1u : 0xD0u)
                               : (diag_ok ? 0xB1u : 0xB0u);
            e[5] = g_sec_state == 0x03u ? 6u : g_sec_state == 0x05u ? 5u : 0u;
            e[6] = (uint8_t)(aw & 0xFF); e[7] = (uint8_t)((aw >> 8) & 0xFF);
        }
        (void)can_send(0x2C8u, e);
    }
}

/* ---- SDO 服务（厂家方言：0x43 四字节读、0x4F 单字节读，均回 0x60；
 * 写命令 0x2F/0x2B/0x2A/
 * 0x23，回 0x60；异常回 0x80 + 中止码）。仅预操作/操作态响应。 ---- */
#define SDO_ABORT_NOOBJ 0x06020000u  /* 对象不存在 */
#define SDO_ABORT_RDONLY 0x06010002u /* 写只读对象 */
#define SDO_ABORT_CMD  0x05040001u   /* 命令字无效 */
static void sdo_reply(uint8_t cmd, uint16_t idx, uint8_t sub,
                      const uint8_t v[4])
{
    uint8_t d[8] = {cmd, (uint8_t)(idx & 0xFFu), (uint8_t)(idx >> 8), sub,
                    v[0], v[1], v[2], v[3]};
    (void)can_send(ID_SDO_TX, d);
}
static void sdo_abort(uint16_t idx, uint8_t sub, uint32_t code)
{
    uint8_t v[4] = {(uint8_t)(code & 0xFFu), (uint8_t)((code >> 8) & 0xFFu),
                    (uint8_t)((code >> 16) & 0xFFu), (uint8_t)(code >> 24)};
    sdo_reply(0x80u, idx, sub, v);
}
/* 普通配置对象。分臂节标定单独校验并保存。 */
static int sdo_lookup(uint16_t idx, uint8_t sub, uint32_t *val, int *writable)
{
    switch (idx) {
    case 0x2000u: if (sub != 0) return 0; *val = g_baud; *writable = 1; return 1;
    case 0x2001u: if (sub != 0) return 0; *val = g_nodeid; *writable = 1; return 1;
    case 0x2002u: if (sub != 0) return 0; *val = g_pdo_period; *writable = 1; return 1;
    case 0x2010u: if (sub != 1) return 0; *val = g_duty; *writable = 1; return 1;
    case 0x2011u: if (sub != 1) return 0; *val = g_struct; *writable = 1; return 1;
    case 0x2022u: if (sub != 1) return 0; *val = g_vehicle; *writable = 1; return 1;
    case 0x2028u:
        if (sub != 1) return 0;
        *val = g_sec_state == 3u;
        *writable = 1;
        return 1;
    default: return 0;
    }
}
static void sdo_store(uint16_t idx, uint8_t sub, uint32_t val)
{
    switch (idx) {
    case 0x2000u: g_baud = val & 0xFFu; break;      /* 只存不换（换波特率须重启） */
    case 0x2001u: g_nodeid = val & 0xFFu; break;    /* 只存不换 */
    case 0x2002u: /* PDO 周期：立即生效，钳 1..200（×10ms） */
        g_pdo_period = (uint8_t)(val < 1u ? 1u : (val > 200u ? 200u : val));
        break;
    case 0x2010u: if (g_duty != val) { g_duty = val; calibration_apply(); } break;
    case 0x2011u: if (g_struct != val) { g_struct = val; calibration_apply(); } break;
    case 0x2022u: if (g_vehicle != (val & 0xFFu)) { g_vehicle = val & 0xFFu; direction_reset(); vehicle_reel_apply(); calibration_apply(); } break; /* 切车型清方向状态 */
    default: break;
    }
    (void)sub;
}
/* 2026-12-24 结构表。仅用于20D4台架原始含钩重试算，不进入运行/保护。
 * 按各车型B/C/E近似；无各节伸出规律，按臂长插值总重心X。
 * 按第3页整臂重量与重心X取矩，未填的重量沿用首行，不累加第4页节重。
 * 只在已确认的节点之间插值，超表范围保留原始采集，不外推。 */
typedef struct { int32_t cm, cg_mm; } boom_point_t;
static int32_t draft_moment(const boom_point_t *p, unsigned n, int32_t kg,
                            int32_t len, int32_t angle)
{
    if (len < p[0].cm || len > p[n-1].cm) return -1;
    for (unsigned i = 1; i < n; i++) {
        if (len > p[i].cm) continue;
        int32_t x = p[i-1].cg_mm + (int64_t)(len-p[i-1].cm) *
                    (p[i].cg_mm-p[i-1].cg_mm)/(p[i].cm-p[i-1].cm);
        /* 同比例余弦投影，输入输出均为mm；kg·mm / 10000 = 0.01t·m */
        return (int32_t)((int64_t)kg * torque_amplitude_cm(x, angle, 0) / 10000);
    }
    return -1;
}

static int32_t h6b_five(int32_t len, int32_t angle)
{
    static const boom_point_t p[] = {{880,4460},{1379,6580},{1878,8690},
                                     {2378,10790},{2877,12900},{3376,14800}};
    return draft_moment(p, sizeof p / sizeof p[0], 4756, len, angle);
}

static int32_t h6b_six(int32_t len, int32_t angle)
{
    static const boom_point_t p[] = {{880,4460},{1504,6700},{2128,8930},
                                     {2752,11160},{3376,13380},{4000,15410}};
    return draft_moment(p, sizeof p / sizeof p[0], 4756, len, angle);
}

static int32_t h5c_five(int32_t len, int32_t angle)
{
    static const boom_point_t p[] = {{890,4555},{1412,6494},{1934,8485},
                                    {2456,10398},{2978,12305},{3500,14176}};
    return draft_moment(p, sizeof p / sizeof p[0], 4446, len, angle);
}

/* JTC10H5B 台架假设：E 已带坐标符号。D、重心Y方向待图纸核对。 */
static int32_t lever_jtc10h5b(int32_t angle)
{
    return cylinder_lever(angle, 461, 170, -75);
}

static int32_t jtc10h5b_five(int32_t len, int32_t angle)
{
    /* 23.88 m 对应的 9.099 存疑，暂跨 18.82..28.94 m 插值。 */
    static const boom_point_t p[] = {{870,4367},{1376,5928},{1882,7514},
                                     {2894,10685},{3400,12271}};
    return draft_moment(p, sizeof p / sizeof p[0], 3762, len, angle);
}

static int32_t trial_weight(unsigned profile, unsigned count, const uint32_t *w)
{
    if (w[15] > 8000 || w[14] > 4000 || (profile != 1 && w[13] != 5))
        return INT32_MIN;
    torque_boom_fn_t boom = profile == 1 ? (w[13] == 5 ? h6b_five : h6b_six) : h5c_five;
    torque_lever_fn_t lever = lever_jtc12;
    if (profile == 4) {
        boom = jtc10h5b_five;
        lever = lever_jtc10h5b;
    }
    torque_cal_t cal = {.cyl_a1_mm2 = w[11]*count, .cyl_a2_mm2 = w[12]*count};
    int32_t weight;
    return torque_weight_centi_t(&cal, lever, boom, (uint16_t)w[17],
            (uint16_t)(w[17]>>16), w[14], w[15], 0, &weight) == TORQUE_OK ?
            weight : INT32_MIN;
}

/* 20D4: diagnostic snapshot only. This object never changes the active harness,
 * rated chart, calibration or GPIO. Pin numbers are one-based kPins, zero unknown.
 * Writes 0..6: nonce, model, bore|rod<<16, cylinders, nine outputs (LE bytes).
 * Reads 7..19: UID, active family, areas, section, length, angle, ADC, pressure,
 * signed N, CRC32 of words 0..18. With profile in word 3 bits 8..31
 * (1 H6B, 2 H5C simplified, 3 H5C normal, 4 JTC10H5B), sub19 is trial 0.01t or INT32_MIN,
 * bit16 of word3 requests the revised H6B/10H5B curves. Earlier controllers
 * reject this bit rather than returning endpoint estimates as revised data.
 * sub20 CRC covers 0..19. Single ordered transaction, no Flash writes. */
static uint32_t model_request(uint8_t cmd, uint8_t sub, uint32_t value, uint32_t *reply)
{
    static uint32_t w[21], start;
    static unsigned next;
    if (cmd == 0x23 && sub == 0 && value) {
        next = 0;
        start = g_ms_acc;
    } else if (!next || next != sub || g_ms_acc - start > 4500u ||
               cmd != (sub < 7 ? 0x23 : 0x43)) {
        next = 0;
        return 0x08000022u;
    }
    next = 0;
    if (sub < 7) w[sub] = value;
    unsigned profile = w[3] >> 8, count = w[3] & 255u;
    if (profile == 0x101u || profile == 0x104u) profile &= 255u;
    unsigned end = profile ? 20u : 19u;
    if (sub == 6) {
        unsigned bore = w[2] & 65535u, rod = w[2] >> 16;
        static const uint16_t sizes[][2] = {{0,0},{210,170},{200,160},{210,160},{180,150}};
        if (w[1] < 101 || w[1] > 999999 || !rod || rod >= bore || bore > 500 ||
            !count || count > 4 || w[6] > 255 || profile >= sizeof sizes / sizeof sizes[0] ||
            (profile && (count != 1 || bore != sizes[profile][0] || rod != sizes[profile][1])))
            return 0x06090030u;
        uint64_t seen = 0;
        for (unsigned i = 0; i < 9; ++i) {
            unsigned p = (w[4+i/4] >> (8*(i%4))) & 255u;
            if (!p) continue;
            if (p > PIN_COUNT || p == 6 || p == 7 || p == 12 || p == 15 ||
                (seen & (1ull << p))) return 0x06090030u;
            seen |= 1ull << p;
        }
        if (g_nmt_state != NMT_OPER || !g_pressure_ready || g_p1_sample_fault ||
            g_p2_sample_fault || !g_len_seen || !g_ang_seen ||
            g_ms_acc - g_len_last_ms > TORQUE_INPUT_TIMEOUT_MS ||
            g_ms_acc - g_ang_last_ms > TORQUE_INPUT_TIMEOUT_MS ||
            (g_sec_state != 3 && g_sec_state != 5)) return 0x08000022u;
        for (unsigned i = 0; i < 3; ++i) w[7+i] = cal_store.uid[i];
        w[10] = g_vehicle;
        w[11] = AREA_MM2(bore, 0);
        w[12] = AREA_MM2(bore, rod);
        w[13] = g_sec_state == 3 ? 6 : 5;
        w[14] = g_len_cm;
        w[15] = g_ang_cdeg;
        w[16] = g_p1_raw | ((uint32_t)g_p2_raw << 16);
        w[17] = g_p1_001mpa | ((uint32_t)g_p2_001mpa << 16);
        int64_t net = (int64_t)g_p1_001mpa*w[11] - (int64_t)g_p2_001mpa*w[12];
        w[18] = (uint32_t)(net*count/100);
        if (profile) w[19] = (uint32_t)trial_weight(profile, count, w);
        w[end] = 0;
        for (unsigned i = 0; i < end; ++i) w[end] = cal_crc_word(w[end], w[i]);
    }
    *reply = w[sub];
    if (sub < end) next = sub + 1u;
    return 0;
}

static void sdo_handle(const uint8_t d[8])
{
    if (g_nmt_state != NMT_PREOP && g_nmt_state != NMT_OPER) return;
    uint8_t cmd = d[0];
    uint16_t idx = (uint16_t)(d[1] | ((uint16_t)d[2] << 8));
    uint8_t sub = d[3];
    uint8_t v[4] = {d[4], d[5], d[6], d[7]};
    if (idx == 0x20D7u) {  /* 传感器两点标定: 01 len_k 02 len_c 03 ang_k 04 ang_c 05 提交存Flash */
        static cal_reel_t pending;
        uint32_t value = v[0] | ((uint32_t)v[1]<<8) | ((uint32_t)v[2]<<16) | ((uint32_t)v[3]<<24);
        if (cmd == 0x43u) { /* 回读当前生效系数供屏回显: 01..04系数 05已存车型(0=未存) */
            int32_t rv;
            if (sub == 1u) rv = g_reel.len_k;
            else if (sub == 2u) rv = g_reel.len_c;
            else if (sub == 3u) rv = g_reel.ang_k;
            else if (sub == 4u) rv = g_reel.ang_c;
            else if (sub == 5u) rv = (int32_t)cal_sensor_vehicle();
            else { sdo_abort(idx, sub, SDO_ABORT_NOOBJ); return; }
            uint8_t r[4] = {(uint8_t)rv, (uint8_t)((uint32_t)rv >> 8),
                            (uint8_t)((uint32_t)rv >> 16), (uint8_t)((uint32_t)rv >> 24)};
            sdo_reply(0x43u, idx, sub, r);
            return;
        }
        if (cmd != 0x23u) { sdo_abort(idx, sub, SDO_ABORT_CMD); return; }
        if (sub == 1u) pending.len_k = (int32_t)value;
        else if (sub == 2u) pending.len_c = (int32_t)value;
        else if (sub == 3u) pending.ang_k = (int32_t)value;
        else if (sub == 4u) pending.ang_c = (int32_t)value;
        else if (sub == 5u) {
            int saved = cal_sensor_save(&pending, g_vehicle);
            if (saved != 1) {
                /* 0=系数无效 06090030; -1=Flash容量/UID 06060001;
                 * -2=写入校验 060600xx, xx=FMC status (bit4=扇区11写保护
                 * WRPERR, bit5=PGAERR, bit6=PGPERR, bit7=PGSERR, bit1=OPERR; A1=BSY stuck A2=not erased
                 * A3=unlock A4=program timeout A5=readback mismatch) */
                sdo_abort(idx, sub, saved == 0 ? 0x06090030u :
                          saved == -1 ? 0x06060001u :
                          0x06060000u | (cal_flash_status() & 0xffu)); return;
            }
            g_reel = pending; direction_reset(); torque_filter_reset(); g_torque_ok = 0;
        } else { sdo_abort(idx, sub, SDO_ABORT_NOOBJ); return; }
        sdo_reply(0x60u, idx, sub, v);
        return;
    }
    if (idx == 0x20D4u) {
        uint32_t value = v[0] | ((uint32_t)v[1]<<8) | ((uint32_t)v[2]<<16) | ((uint32_t)v[3]<<24);
        uint32_t result;
        uint32_t error = model_request(cmd, sub, value, &result);
        if (error) { sdo_abort(idx, sub, error); return; }
        uint8_t r[4] = {result, result>>8, result>>16, result>>24};
        sdo_reply(0x60u, idx, sub, r);
        return;
    }
    if (idx == CAL_FIVE || idx == CAL_SIX) {
        const torque_cal_t *cal = idx == CAL_FIVE ? &kTorqueCal5 : &kTorqueCal;
        uint32_t value = v[0] | ((uint32_t)v[1] << 8) | ((uint32_t)v[2] << 16) |
                         ((uint32_t)v[3] << 24);
        uint32_t reply = 0;
        int changed = 0;
        uint32_t error = cal_request(idx, cmd, sub, value, g_ms_acc, calibration_context(),
                cal_pack(cal->k_scale_permille, cal->corr_centi_t),
                calibration_inhibits(g_ms_acc), &reply, &changed);
        if (error) { sdo_abort(idx, sub, error); return; }
        if (changed) calibration_apply();
        uint8_t r[4] = {(uint8_t)reply, (uint8_t)(reply >> 8),
                         (uint8_t)(reply >> 16), (uint8_t)(reply >> 24)};
        sdo_reply(0x60u, idx, sub, r);
        return;
    }
    if (cmd == 0x43u || cmd == 0x4Fu) {  /* 读：4字节或1字节（安卓车型页用0x4F） */
        if (idx == 0x2028u && sub == 1 && g_sec_state != 3 && g_sec_state != 5) {
            sdo_abort(idx, sub, 0x08000022u);
            return;
        }
        uint32_t val = 0; int wr = 0;
        if (!sdo_lookup(idx, sub, &val, &wr)) { sdo_abort(idx, sub, SDO_ABORT_NOOBJ); return; }
        uint8_t r[4] = {(uint8_t)(val & 0xFFu), (uint8_t)((val >> 8) & 0xFFu),
                        (uint8_t)((val >> 16) & 0xFFu), (uint8_t)(val >> 24)};
        sdo_reply(0x60u, idx, sub, r);
        return;
    }
    if (cmd == 0x2Fu || cmd == 0x2Bu || cmd == 0x2Au || cmd == 0x23u) {  /* 写 */
        /* 旧 1010:00 只保留拉线参数，不提交任何待写重量。 */
        if (idx == 0x1010u && sub == 0) {
            if (cmd == 0x23u && d[4] == 's' && d[5] == 'a' && d[6] == 'v' && d[7] == 'e') {
                if (cal_save_legacy(&g_reel)) sdo_reply(0x60u, idx, sub, v);
                else sdo_abort(idx, sub, SDO_ABORT_CMD);
            }
            else sdo_abort(idx, sub, SDO_ABORT_CMD);
            return;
        }
        /* 安卓车型选择页发 0x1011:01 "load"；兼容原厂/手册使用的 :00。 */
        if (idx == 0x1011u && (sub == 0u || sub == 1u)) {
            if (cmd == 0x23u && d[4] == 'l' && d[5] == 'o' && d[6] == 'a' && d[7] == 'd') {
                if (cal_reload(&g_reel, sub == 1u)) {
                    vehicle_reel_apply(); /* 重载后重套车型/传感器标定, 防旧Flash值覆盖已存标定 */
                    direction_reset();
                    calibration_apply();
                    sdo_reply(0x60u, idx, sub, v);
                } else sdo_abort(idx, sub, 0x06060000u);
            } else sdo_abort(idx, sub, SDO_ABORT_CMD);
            return;
        }
        uint32_t cur = 0; int wr = 0;
        if (!sdo_lookup(idx, sub, &cur, &wr)) { sdo_abort(idx, sub, SDO_ABORT_NOOBJ); return; }
        if (!wr) { sdo_abort(idx, sub, SDO_ABORT_RDONLY); return; }
        uint32_t val = (uint32_t)d[4] | ((uint32_t)d[5] << 8) |
                       ((uint32_t)d[6] << 16) | ((uint32_t)d[7] << 24);
        sdo_store(idx, sub, val);
        sdo_reply(0x60u, idx, sub, v);
        return;
    }
    sdo_abort(idx, sub, SDO_ABORT_CMD);
}

/* ---- NMT 管理帧 0x001（DLC 2：cmd, nodeID；nodeID 0=全部） ---- */
static void nmt_handle(const uint8_t d[8], uint8_t dlc)
{
    if (dlc < 2) return;
    uint8_t cmd = d[0];
    uint8_t nid = d[1];
    if (nid != 0 && nid != NODE_ID) return;
    if (cmd == 0x02u || cmd == 0x80u) {
        direction_reset();
        torque_filter_reset();
        cal_reset();
    }
    switch (cmd) {
    case 0x01u: g_nmt_state = NMT_OPER; g_hb_stop_sent = 0; break;  /* 启动 */
    case 0x02u: /* 停止：发一次 [0x04] 心跳后总线关闭（仍收 NMT 以恢复） */
        g_nmt_state = NMT_STOP; g_hb_stop_sent = 0; break;
    case 0x80u: g_nmt_state = NMT_PREOP; g_hb_stop_sent = 0; break; /* 预操作 */
    case 0x81u: case 0x82u: break; /* 复位命令手册标未使用：忽略 */
    default: break;
    }
}

/* ---- CAN 接收轮询（FIFO0）：每轮最多取 8 帧，绝不无界循环 ----
   只关心 ID 192（QH6546 过卷/接近）；其余帧读后直接丢弃释放。 */
static void can_poll_rx(uint32_t now_ms)
{
    for (int n = 0; n < 8; n++) {
        if ((CAN_RF0R & 3u) == 0) break;  /* FIFO0 空（FMP0=0） */
        uint32_t rir = CAN_RI0R;
        uint16_t id = (uint16_t)((rir >> 21) & 0x7FFu);
        uint32_t rdt = CAN_RDT0R;          /* DLC 在低 4 位 */
        uint8_t dlc = (uint8_t)(rdt & 0xFu);
        uint32_t rdl = CAN_RDL0R;
        uint32_t rdh = CAN_RDH0R;
        CAN_RF0R |= (1u << 5);             /* RFOM0：释放邮箱 */
        uint8_t d[8] = {(uint8_t)(rdl & 0xFFu), (uint8_t)((rdl >> 8) & 0xFFu),
                        (uint8_t)((rdl >> 16) & 0xFFu), (uint8_t)((rdl >> 24) & 0xFFu),
                        (uint8_t)(rdh & 0xFFu), (uint8_t)((rdh >> 8) & 0xFFu),
                        (uint8_t)((rdh >> 16) & 0xFFu), (uint8_t)((rdh >> 24) & 0xFFu)};
        /* L50-C2S 拉线盒扩展帧 0x14020010（2026-12-10 旧实车日志拟合）：
         * B0-B1 长度原始、B2-B3 角度原始（大端）；臂长(cm)=1.2335*原始-365，
         * 角度(0.01°)=2.961*原始-2055。台架喂 198/1A8 仍保留作替身输入。 */
        if ((rir & 6u) == 4u && ((rir >> 3) & 0x1FFFFFFFu) == 0x14020010u && dlc >= 4) {
            g_len_raw = (uint16_t)((d[0] << 8) | d[1]);
            g_ang_raw = (uint16_t)((d[2] << 8) | d[3]);
            g_len_cm = (int32_t)((g_reel.len_k * (int32_t)g_len_raw) / 10000 + g_reel.len_c);
            if (g_vehicle == 32u && g_len_cm < 880) g_len_cm = 880; /* 基本臂缩到位显示8.8, 拉线重复性不显8.7 */
            g_ang_cdeg = (int32_t)((g_reel.ang_k * (int32_t)g_ang_raw) / 1000 + g_reel.ang_c); /* 角度系数逐车标定，存Flash */
            g_len_last_ms = g_ang_last_ms = now_ms;
            g_len_seen = g_ang_seen = 1u;
            continue;
        }
        if (id == ID_NMT) { nmt_handle(d, dlc); continue; }
        if (id == ID_HOST_HB) { g_host_hb_last_ms = now_ms; g_com_ok = 1; continue; }
        if (id == ID_SDO_RX) {
            if (!(rir & 6u) && dlc == 8u) sdo_handle(d); /* 标准数据帧 */
            continue;
        }
        if (id == ID_PDO_LEN && !(rir & 6u) && dlc == 8) {
            g_len_cm = (int32_t)(d[6] | (d[7] << 8));
            g_len_last_ms = now_ms;
            g_len_seen = 1u;
            continue;
        }
        if (id == ID_PDO_ANG && !(rir & 6u) && dlc >= 4) {
            int32_t a = (int32_t)(d[2] | (d[3] << 8));
            if (a > 32767) a -= 65536;
            g_ang_cdeg = a;
            g_ang_last_ms = now_ms;
            g_ang_seen = 1u;
            continue;
        }
        if (id == ID_QH6546) {
            uint8_t b1 = d[1];  /* v2.12：0x192 正确解码读 d[1]（upload-10 实测：副钩 bit0、主钩 bit1；手册 bit8/bit7 是错的） */
            uint8_t b4 = d[3];  /* byte4（1-based）= data[3] */
            /* 厂家资料 1-based 记位：bit8=0x80、bit7=0x40；待实车核对 */
            /* 2026-12-11 实车：正常态 b1=0x03（原厂报文同），0x01=副钩过卷、
             * 0x02=主钩过卷（upload-10），0x00=正常（旧车）。0x03 不能按双位解。 */
            g_over_hoist_aux  = (b1 == 0x01);
            g_over_hoist_main = (b1 == 0x02);
            g_proximity       = (b4 & (1u << 7)) != 0;  /* byte4 bit8 接近开关 */
            g_qh6546_last_ms  = now_ms;
        }
    }
}

/* ---- 全矩阵扫一轮：8 槽 × 12 路，填 g_raw 并更新最大值 ----
   每槽选通后等 1ms 沉降；单通道双转弃首值。约 20ms，1 秒扫一轮。 */
static void matrix_sweep(void)
{
    g_sweep_max = 0;
    for (uint8_t slot = 0; slot < 8; slot++) {
        mux_select(slot);
        delay_us(1000);
        for (uint8_t i = 0; i < NCH; i++) {
            uint16_t v = adc_read(kChans[i].adc, kChans[i].ch);
            g_raw[slot][i] = v;
            if (v > g_sweep_max) g_sweep_max = v;
        }
    }
}

/* ---- 读一个 DI 通道原始值（动作模式下每 50ms 调用） ---- */
static uint16_t di_checked(int slot, int ch_idx, int *valid)
{
    mux_select((uint8_t)slot);
    delay_us(1000);
    uint32_t acc = 0;
    for (int i = 0; i < 2; i++) {
        acc += adc_checked(kChans[ch_idx].adc, kChans[ch_idx].ch, valid);
    }
    return (uint16_t)(acc / 2u);
}

static uint16_t di_read(int slot, int ch_idx)
{
    int valid = 1;
    return di_checked(slot, ch_idx, &valid);
}

/* 只判到位，不驱动推杆。伸端五节时有约3615残压；
 * 缩端2049..3900保留为不确定，不能因提高门槛而误放行六节。 */
static uint8_t section_sample(uint16_t ext, uint16_t ret, int valid, uint32_t now)
{
    static uint8_t candidate, count;
    static uint32_t last;
    uint8_t state = 1;
    if (valid && ext <= 4095u && ret <= 4095u) {
        if (ext > 3900u && ret <= 2048u) state = 3;
        if (ret > 3900u && ext < 3900u) state = 5;
    }
    if (state == 1 || state != candidate || now - last > 100u) count = 0;
    candidate = state;
    last = now;
    if (state == 1) return 1;
    if (count < 3) ++count;
    return count == 3 ? state : 1;
}

/* ================= 动作主程序 =================
   DI 未确认时为 DI-HUNT 模式：已确认阀全关断，只发诊断帧；
   DI 填入后为动作模式：主令/模式/过卷逻辑驱动 3 个已确认阀
   （伸缩阀未定、卷扬阀无逻辑，两组脚恒为 0）。 */
int main(void)
{
    clock_force_hsi16();
    RCC_AHB1ENR |= 0x1Fu;  /* GPIOA-E 时钟 */
    (void)RCC_AHB1ENR;
    RCC_APB2ENR |= (1u << 8) | (1u << 9) | (1u << 10);  /* ADC1/2/3 时钟 */
    /* SysTick仅作delay_us基准，不开中断（向量表仅16项，开总中断
       台架实测喂帧挂死）。毫秒计时走DWT周期计数器轮询。 */
    STK_LOAD = 16000u - 1u;
    STK_VAL = 0;
    STK_CTRL = (1u << 2) | 1u;  /* 处理器时钟 + 使能，无中断 */
    REG32(0xE000EDFCu) |= (1u << 24);  /* DEMCR TRCENA */
    DWT_CYCCNT = 0;
    REG32(0xE0001000u) |= 1u;          /* DWT_CTRL CYCCNTENA */
    g_cyc_last = DWT_CYCCNT;

    /* 已确认的 3 个阀脚推挽输出，初始全关断（安全默认）；伸缩/卷扬脚
       不单配输出，由下面的 all_outputs_low() 循环统一置低 */
    gpio_output(kValveMaster.base, kValveMaster.pin); pin_write(&kValveMaster, 0);
    gpio_output(kValveLuffUp.base, kValveLuffUp.pin); pin_write(&kValveLuffUp, 0);
    gpio_output(kValveLuffDn.base, kValveLuffDn.pin); pin_write(&kValveLuffDn, 0);
    /* 保留历史编号，gpio_output 和 pin_write 均排除推杆。 */
    for (unsigned i = 0; i < PIN_COUNT; i++) {
        gpio_output(kPins[i].base, kPins[i].pin);
        pin_write(&kPins[i], 0);
    }
    gpio_output(GPIOE_BASE, 12); gpio_output(GPIOE_BASE, 13); gpio_output(GPIOE_BASE, 14);  /* 复用选通脚 */
    gpio_output(GPIOA_BASE, 15);   /* PA15 置高（原厂上电即高；freq_demo v2/v3 同款） */
    BSRR(GPIOA_BASE) = (1u << 15);
    /* 12 路模拟脚为模拟模式（与 freq_demo v3 一致，含 PC2） */
    gpio_analog(GPIOA_BASE, 4); gpio_analog(GPIOA_BASE, 5);
    gpio_analog(GPIOA_BASE, 6); gpio_analog(GPIOA_BASE, 7);
    gpio_analog(GPIOB_BASE, 0); gpio_analog(GPIOB_BASE, 1);
    for (uint8_t pp = 0; pp <= 5; pp++) gpio_analog(GPIOC_BASE, pp);
    {
        uint32_t v = MODER(GPIOA_BASE);   /* PA12 输出（心跳灯） */
        v &= ~(3u << 24); v |= (1u << 24);
        MODER(GPIOA_BASE) = v;
        BSRR(GPIOA_BASE) = (1u << (12 + 16));
    }
    adc_init();
    can_init_250k();
    param_load(); /* 上电只恢复本机有效记录，不恢复机械臂节。 */

    /* DI 是否已确认：两个通道的 slot 与 ch 全部填入才算确认 */
    const int di_ready = (DI_MASTER_SLOT >= 0) && (DI_MASTER_CH >= 0) &&
                         (DI_MODE_SLOT >= 0) && (DI_MODE_CH >= 0);

    uint32_t ms = 0;
    uint32_t last_status = 0;
    uint32_t last_sweep = 0;
    uint32_t last_di = 0;
    uint32_t last_hb = 0;
    uint32_t last_pdo = 0;
    uint8_t  cnt = 0;
    uint16_t di_master_raw = 0;
    uint16_t di_mode_raw = 0;
    uint16_t di_force_raw = 0;
    uint16_t di_ovld_raw = 0;
    uint8_t  dump_slot = 0;
    for (;;) {
        ms = ms_now();                    /* 真实毫秒（DWT 轮询） */
        REG32(0x40003000u) = 0xAAAAu;     /* IWDG 喂狗 */
        can_poll_rx(ms);

        /* ---- 输入采样（50ms）：主令/模式/P1/P2 ---- */
        if (di_ready && (ms - last_di >= 50u)) {
            last_di = ms;
            di_master_raw = di_read(DI_MASTER_SLOT, DI_MASTER_CH);
            di_mode_raw = di_read(DI_MODE_SLOT, DI_MODE_CH);
            di_force_raw = di_read(DI_FORCE_SLOT, DI_FORCE_CH);
            di_ovld_raw = di_read(DI_OVLD_SLOT, DI_OVLD_CH);
            int ok1 = 1, ok2 = 1;
            uint16_t r1 = di_checked(P1_SLOT, P1_CH, &ok1);
            uint16_t r2 = di_checked(P2_SLOT, P2_CH, &ok2);
            int valid = 1;
            uint16_t ext = di_checked(DI_PSH_EXT_SLOT, DI_PSH_EXT_CH, &valid);
            uint16_t ret = di_checked(DI_PSH_RET_SLOT, DI_PSH_RET_CH, &valid);
            g_sec_state = section_sample(ext, ret, valid, ms);
            pressure_update(r1, r2);
            trace_sample(r1, r2, ok1, ok2);
        }
        if (ms - last_sweep >= 1000u) {   /* 每秒全矩阵扫一轮（HUNT 定位用），扫完即发该槽组帧 */
            last_sweep = ms;
            matrix_sweep();
            /* 0x7A2 矩阵组帧：4 帧发一个槽的 12 路原始值，8 秒发完全部 8 个槽；
               字节 6 高半字节=槽号、低半字节=帧序号，字节 7 滚动计数（diag_mimic 同款格式） */
            for (uint8_t f = 0; f < 4; f++) {
                uint8_t d[8];
                for (uint8_t k = 0; k < 3; k++) {
                    uint16_t v = g_raw[dump_slot][f * 3u + k];
                    d[k * 2u] = (uint8_t)(v & 0xFF);
                    d[k * 2u + 1u] = (uint8_t)(v >> 8);
                }
                d[6] = (uint8_t)((dump_slot << 4) | f);
                d[7] = cnt++;
                (void)can_send(ID_RAWGROUP, d);
            }
            dump_slot = (uint8_t)((dump_slot + 1u) & 7u);
        }

        /* ---- 动作逻辑（文件 03 字面；方向由液压先导手柄给，模块只做使能/互锁） ----
         * v2 变化：变幅/伸缩阀不再以主令为门控。文件 03 对 J1-4/J1-5 写的是
         * “默认得电”、对 J1-18/J1-21 写的是模式切换得电，均无主令条件；
         * 只有主控阀 J1-2 由主令门控（无油压时其余阀得电亦不动）。v1 的
         * 主令门控属偏离原厂，v2 按文件 03 字面执行，台架对照原厂验证。 */
        uint8_t master_on = 0;
        uint8_t telesc = 0;
        if (di_ready) {
            master_on = (di_master_raw > DI_HIGH_RAW) ? 1u : 0u;
            telesc = (di_mode_raw > DI_HIGH_RAW) ? 1u : 0u;
            if (DI_MODE_INVERT) telesc = (uint8_t)(telesc ^ 1u);
        }
        uint8_t over_hoist = (g_over_hoist_main || g_over_hoist_aux) ? 1u : 0u;
        uint8_t qh_timeout = ((ms - g_qh6546_last_ms) > QH6546_TIMEOUT_MS) ? 1u : 0u;
        uint8_t host_timeout = ((ms - g_host_hb_last_ms) > HOST_HB_TIMEOUT_MS) ? 1u : 0u;
        if (host_timeout) g_com_ok = 0;   /* 8 秒无主机心跳：通信故障，只报警不锁阀 */
        g_force_on = (di_force_raw > DI_HIGH_RAW) ? 1u : 0u;  /* J1-7 强制: 按下旁路全部切断, 所有动作可动(用户2026-12-30定) */
        uint8_t cut_dn = ((over_hoist || qh_timeout) && !g_force_on) ? 1u : 0u;  /* 切落幅阀与伸臂阀（文件 03）；缩臂阀不参与切断；强制旁路 */
        uint8_t cut_winch_main = ((g_over_hoist_main || qh_timeout) && !g_force_on) ? 1u : 0u;  /* 切主卷起阀；强制旁路 */
        uint8_t cut_winch_aux = ((g_over_hoist_aux || qh_timeout) && !g_force_on) ? 1u : 0u;  /* 切副卷起阀；强制旁路 */
#if OVERLOAD_CUT_ENABLE
        /* 超载切断（v1 未接：无标定压力与臂长/角度，百分比算不出；恒 0 占位） */
        uint8_t overload = 0;
        if (overload && !g_force_on) cut_dn = 1u;
#endif
        /* 0x2D8 按屏位定义发（旧自研位0x02在屏眼里是设备故障, 全程假故障）:
           byte0 bit0超载 bit2过卷 bit7强制; byte2压力1/2断线编码1。
           主机/0x192超时屏无对应位, 不再塞进故障帧。 */
        g_fault = 0;
        g_fault_b2 = 0;
        if (g_torque_ok && (!g_torque.rated_valid || g_torque.pct_x100 >= 10000u))
            g_fault |= (1u << 0); /* 额定查不到显0但报警 */
        if (over_hoist) g_fault |= (1u << 2);
        if (g_force_on) g_fault |= (1u << 7);
        if (ms >= 100u) {
            if (g_p1_sample_fault) g_fault_b2 |= 1u;
            if (g_p2_sample_fault) g_fault_b2 |= (1u << 2);
        }
        (void)qh_timeout; (void)host_timeout;
        /* 0x1F8 IO 状态字节（屏源码位表） */
        g_io_b0 = (uint8_t)(0x80u | (master_on ? 1u : 0u));
        /* byte4: bit0主令 bit1强制 bit2超载解除 bit4模式 bit6过卷信号(正常态高,
           原厂57=0101 0111); byte5 bit0副钩过卷信号(正常态高, 原厂01) */
        g_io_b4 = (uint8_t)((master_on ? 1u : 0u) | (g_force_on ? (1u << 1) : 0u) | ((di_ovld_raw > DI_HIGH_RAW) ? (1u << 2) : 0u) | (telesc ? (1u << 4) : 0u) | ((!g_over_hoist_main && !qh_timeout) ? (1u << 6) : 0u));
        g_io_b5 = (uint8_t)((!g_over_hoist_aux && !qh_timeout) ? 1u : 0u);
        g_io_b2 = 0x08u; /* byte2 不是超载解除位（屏读 byte4 bit2），恢复原厂基线 */
        if (di_ready) {
            all_outputs_low();  /* v2.1：先把 45 脚全置低，再按逻辑写已确认阀 */
            pin_write(&kPressureEnableP1, 1); /* PB9 大腔压力采样使能常高 */
            pin_write(&kPressureEnableP2, 1); /* PB6 小腔压力采样使能常高 */
            pin_write(&kValveMaster, master_on);
            pin_write(&kValveLuffUp, !telesc);
            pin_write(&kValveLuffDn, !telesc && !cut_dn);
            pin_write(&kValveTeleUp, telesc && !cut_dn);  /* v2.4：伸臂阀 PB14 已确认，接回驱动 */
            pin_write(&kValveTeleDn, telesc);  /* v2.3：缩臂阀 PD13 已确认，接回驱动 */
            pin_write(&kValveWinchMainUp, !cut_winch_main);  /* v2.5：主卷起默认得电，主钩过卷/超时切断 */
            pin_write(&kValveWinchMainDn, 1);  /* v2.5：主卷落默认得电、常通（文件 03 无切断条件） */
            pin_write(&kValveWinchAuxUp, !cut_winch_aux);  /* v2.6：副卷起默认得电，副钩过卷/超时切断 */
            pin_write(&kValveWinchAuxDn, 1);  /* v2.6：副卷落默认得电、常通（文件 03 无切断条件） */
        } else {
            /* DI-HUNT 模式：已确认阀强制全关断 */
            all_outputs_low();  /* v2.1：其余脚也全低 */
            pin_write(&kPressureEnableP1, 1); /* PB9 大腔压力采样使能常高 */
            pin_write(&kPressureEnableP2, 1); /* PB6 小腔压力采样使能常高 */
            pin_write(&kValveMaster, 0);
            pin_write(&kValveLuffUp, 0);
            pin_write(&kValveLuffDn, 0);
            pin_write(&kValveTeleUp, 0);
            pin_write(&kValveTeleDn, 0);
            pin_write(&kValveWinchMainUp, 0);
            pin_write(&kValveWinchMainDn, 0);
            pin_write(&kValveWinchAuxUp, 0);
            pin_write(&kValveWinchAuxDn, 0);
        }

        /* ---- NMT 心跳与 PDO ----
         * INIT：上电发一次 [0x00] 后自动转预操作；STOP：发一次 [0x04] 后停发
         * （仍收 NMT 以恢复）；PREOP/OPER：每 1000ms 发心跳；PDO 只在操作态发。 */
        if (g_nmt_state == NMT_INIT && !g_hb_init_sent) {
            send_heartbeat(NMT_INIT);
            g_hb_init_sent = 1;
            g_nmt_state = NMT_PREOP;
        }
        if (ms - last_hb >= 1000u) {
            last_hb = ms;
            if (g_nmt_state == NMT_PREOP) send_heartbeat(NMT_PREOP);
            else if (g_nmt_state == NMT_OPER) send_heartbeat(NMT_OPER);
            else if (g_nmt_state == NMT_STOP && !g_hb_stop_sent) {
                send_heartbeat(NMT_STOP);
                g_hb_stop_sent = 1;
            }
        }
        if (g_nmt_state == NMT_OPER &&
            (ms - last_pdo) >= ((uint32_t)g_pdo_period * 10u)) {
            last_pdo = ms;
            send_pdos(ms);
        }

        /* PA12 双闪心跳（周期 2000ms：0-100ms 亮、100-200ms 灭、200-300ms 亮） */
        {
            uint32_t ph = ms % 2000u;
            if (ph < 100u || (ph >= 200u && ph < 300u)) BSRR(GPIOA_BASE) = (1u << 12);
            else BSRR(GPIOA_BASE) = (1u << (12 + 16));
        }

        /* ---- 0x7A0 状态帧：每 250ms ----
           字节 0-3：ms 计数 LE；字节 4：滚动计数；
           字节 5：模式标志（见 README 表）——HUNT 模式基值 0xA5，
                   动作模式基值 0x25（bit7：1=HUNT、0=动作）；
           字节 6-7：本轮全矩阵最大值 LE（diag_mimic 同款）。 */
        if (ms - last_status >= 250u) {
            last_status = ms;
            uint8_t b5 = di_ready ? (uint8_t)0x25u : (uint8_t)0xA5u;
            if (qh_timeout) b5 |= (1u << 6);
            if (over_hoist) b5 |= (1u << 4);
            if (di_ready && telesc) b5 |= (1u << 3);
            if (di_ready && master_on) b5 |= (1u << 1);
            uint8_t d[8] = { (uint8_t)(ms & 0xFFu), (uint8_t)((ms >> 8) & 0xFFu),
                             (uint8_t)((ms >> 16) & 0xFFu), (uint8_t)((ms >> 24) & 0xFFu),
                             cnt++, b5,
                             (uint8_t)(g_sweep_max & 0xFFu), (uint8_t)((g_sweep_max >> 8) & 0xFFu) };
            (void)can_send(ID_STATUS, d);
        }

        if ((REG32(0x40006418u) & (1u << 2)) != 0) can_init_250k();  /* Bus-Off 自恢复 */
        /* Yield to normal traffic. Never queue an old sample after NMT stop. */
        if (g_nmt_state != NMT_OPER || ms - last_di >= 50u) trace_pending = 0;
        if (trace_pending && (CAN_TSR & (1u << 26))) {
            (void)can_send(0x7a4u, adc_trace);
            trace_pending = 0;
        }
        delay_ms(5);  /* DWT 计时，轮内工作时间不再丢失 */
    }
    return 0;
}
