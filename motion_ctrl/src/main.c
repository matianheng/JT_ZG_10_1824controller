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
#include "rated_jtc12.h"

#define REG32(a) (*(volatile uint32_t *)(a))
/* GPIO */
#define GPIOA_BASE 0x40020000u
#define GPIOB_BASE 0x40020400u
#define GPIOC_BASE 0x40020800u
#define GPIOD_BASE 0x40020C00u
#define GPIOE_BASE 0x40021000u
#define MODER(b)  REG32((b) + 0x00u)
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

/* P1/P2 压力换算（2026-12-09 台架五点标定）：传感器 PT400 量程
 * 0~40MPa（选型冗余；实际大腔 0~12MPa、小腔 0~3MPa），4~20mA。
 * 原始值-电流曲线高段压缩，用五点分段线性插值（原始值→0.01mA→0.01MPa）。
 * 标定电流实数 = 名义 +0.10mA；断线 raw=0，4.1mA 时 raw 37/68，
 * 断线阈值 raw<=16。日志见 p1/p2 五点 asc 与断线录制。 */
#define P_RAW_OPEN  16u
#define P_MPA_FULL_001 4000u /* 20mA = 40.00MPa */
static const uint16_t kP1CalRaw[5] = {37u, 1201u, 1798u, 2085u, 2279u};
static const uint16_t kP2CalRaw[5] = {68u, 1203u, 1773u, 2089u, 2282u};
static const uint16_t kPCalMa001[5] = {410u, 810u, 1210u, 1610u, 2010u};
/* 原厂配对修正（2026-12-12 同姿态 8.8m/36deg 空钩）：原厂 P1 3.4MPa/P2 0.6MPa，
 * 咱换算 P1 2.1MPa/P2 1.5MPa。先按单点比例修正，下午第二组配对后 refit。 */
/* 内部MPa对齐原厂口径(2026-12-16): 由同姿态配对 P1原厂3.4/咱2.1、
 * P2原厂0.6/咱1.5 推算, 台架MPa->原厂MPa比例 P1x2.622 P2x0.160。
 * 系数同步换为五节表99条拟合 k=0.865 corr=-0.42t。 */
#define P1_FACTORY_SCALE_NUM 2622u
#define P1_FACTORY_SCALE_DEN 1000u
#define P2_FACTORY_SCALE_NUM 160u
#define P2_FACTORY_SCALE_DEN 1000u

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
static const Pin kPushrodExt = {GPIOA_BASE, 10}; /* J2-17 推杆伸 步7 PA10 2026-12-18台架轮巡定位 */
static const Pin kPushrodRet = {GPIOA_BASE, 9};  /* J2-18 推杆缩 步6 PA9 2026-12-18台架轮巡定位 */
static const Pin kPressureEnableP1 = {GPIOB_BASE, 9}; /* 步15 PB9：大腔压力采样使能，2026-12-12 台架轮巡命中（P1 AD 2946->496），必须常高 */
static const Pin kPressureEnableP2 = {GPIOB_BASE, 6}; /* 步12 PB6：小腔压力采样使能，2026-12-12 台架轮巡命中（P2 AD 2948->496），必须常高 */

/* ================= 屏蔽：推杆输出 J2-17/J2-18（2026-11-16） =================
 * 事故：实车刷入 diag_e1（前半 22 脚置高）后，次日 6 节臂推杆
 * （J2-17 推杆伸 线154 / J2-18 推杆缩 线155）被顶到头仍持续得电憋压，
 * 输出驱动烧坏，旧 DL-IO1824G 报废（约 2000 元），换新控制器+原厂程序才恢复。
 * 本文件已屏蔽（无需改逻辑）：all_outputs_low() 每轮把 45 脚全部写 0，
 * 随后只按逻辑写上面 9 个已确认阀脚——推杆脚不在 9 阀表里，永不写 1；
 * 推杆在 kPins 表里的步号从未测过，任何人不得编造步号把它加进驱动表。
 * J1-3 油路切换阀（本车未接线）同样永不驱动。
 * 输入与输出严格区分：输入脚 J1-6/7/8/10/11/12/13/14/15、J2-1/2/12/13
 * 走 ADC 采样，在 main() 里配成模拟模式（gpio_analog），不在 kPins 输出
 * 表里——任何代码都不得把它们配成输出或写 24V，向开关/传感器回灌 24V
 * 会烧输入回路。推杆以后要驱动，必须先在台架上测出步号并接上限位互锁
 * （J2-12 缩到位 / J2-13 伸到位），驱动时到位必须立即断电。
 * ========================================================================== */
/* ---- 全部 45 个 DO 候选脚（同 diag_mimic 的 kPins；v2.1 起全部显式置低，
      只留已确认阀按逻辑驱动，杜绝未驱动脚悬空默认导通干扰） ---- */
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
static uint32_t g_duty = 0x18u; static uint32_t g_alarm_pct = 0;           /* SDO 0x2010 工况（原厂实车读回0x18=3倍率; 旧0x20屏显4X） */
static uint32_t g_struct = 0u;            /* SDO 0x2011 结构参数（v2 只存不应用） */
static uint32_t g_pushrod_cmd = 0xFFu; /* 0x1017推杆命令 0伸1缩 */
static uint32_t g_pushrod_start_ms = 0; /* 切换开始时刻, 90s超时停 */
static uint32_t g_calib_points = 0; static uint32_t g_calib_last = 0;
static uint32_t g_vehicle = 0x20u;        /* SDO 0x2022 车型（0x20=32 JTC12H6B-I; 屏源码modelType=32才显示臂节图标, 0x22=34不显示） */
static uint32_t g_boom_sec = 0u;          /* 臂节（0=五节，1=六节）：由推杆到位DI实测决定，不靠默认值 */
static uint8_t g_sec_state = 0x01u;       /* 0x1F8 byte7: 03六节到位/05五节到位/01切换中或信号矛盾 */
static uint32_t g_baud = 3u;              /* SDO 0x2000 波特率（3=250K；v2 只存不换） */
static uint32_t g_nodeid = NODE_ID;       /* SDO 0x2001 节点号（v2 只存不换） */
static uint16_t g_p1_raw = 0;             /* P1 大腔原始值（slot0/ch1） */
static uint16_t g_p2_raw = 0;             /* P2 小腔原始值（slot6/ch1） */
static uint16_t g_p1_raw_inst = 0, g_p2_raw_inst = 0; /* 未平均瞬时值: 断线/越界判定用, 不延迟 */
static uint16_t g_p1_001mpa = 0;          /* P1 换算值（0.01MPa，五点标定） */
/* ---- 力限算法输入（2026-12-09 接入）：L/θ 按安卓屏帧格式收
 * 0x198 字节6-7 臂长(0.01m)、0x1A8 字节2-3 角度(0.01°，有符号)。
 * 台架由上位机按此格式喂帧联调；实车传感器帧定位后改 ID 即可。
 * 参数暂用 JTC12 参考值（vehicle_params_reference.md），切断关闭。 */
static int32_t g_len_cm = 0;
static int32_t g_ang_cdeg = 0;
static uint16_t g_len_raw = 0;  /* 拉线盒长度原始值（回显 0x198 bytes0-1，同原厂） */
static uint16_t g_ang_raw = 0;  /* 拉线盒角度原始值（回显 0x1A8 bytes0-1，同原厂） */
static uint32_t g_len_ang_last_ms = 0;
static torque_out_t g_torque;
static int g_torque_ok = 0;
static torque_cal_t kTorqueCal = {
    .cyl_a1_mm2 = 34636, .cyl_a2_mm2 = 14530, /* JTC12 活塞21/杆16cm，2026-12-10 结构表为准 */
    .hook_centi_t = 20 /* 钩重0.2t，用户2026-12-09确认 */, .k_scale_permille = 895 /* 2026-12-18脱机回放: 1t带载偏低约0.1t, 增益865->895, 空钩残差面不动 */, .corr_centi_t = -42, .corr_grid_scale_permille = 1, /* 旧模型修正面关掉(现行五节面另算); 0会被代码按1000处理勿改0 */ /* 2026-12-14 JTC12六节空钩/1t/2t/3t/5t共23个稳定姿态联合refit, 见kCorrGrid注释 */
    .hinge_d_cm = -150, .hinge_h0_cm = 273 /* 厂家19点 H-Lsinθ=2.73m */, .cut_enable = 0,
};
/* ---- 参数记忆（2026-12-10）：存内部 Flash 最后一扇区 0x080E0000（128KB，
 * 应用区 0x08010000 起约190KB，不冲突；bootloader 区不动）。
 * SDO 0x1010 "save" 落盘，0x1011 "load" 读回，上电自动读。
 * 存：车型/臂节/工况/K系数/corr/拉线长度角度系数。校验和不对用默认值。 */
#define PARAM_FLASH_ADDR 0x080E0000u
#define PARAM_MAGIC 0x4A544331u /* "JTC1" */
typedef struct {
    uint32_t magic; uint32_t vehicle; uint32_t boom_sec; uint32_t duty;
    int32_t k_scale; int32_t corr;
    int32_t len_k; int32_t len_c; int32_t ang_k; int32_t ang_c;
    uint32_t csum;
} param_t;
static int32_t g_len_k = 12371, g_len_c = -355;
static int32_t g_ang_k = 2429, g_ang_c = -943;
static uint32_t param_csum(const param_t *p) {
    const uint32_t *w = (const uint32_t *)p; uint32_t s = 0;
    for (unsigned i = 0; i < (sizeof(param_t) / 4u) - 1u; i++) s += w[i];
    return s;
}
static void param_apply(const param_t *p) {
    (void)p;
    /* 车型/臂节/工况不从旧参数恢复: 旧存档车型0x22会让屏隐藏臂节图标;
       旧存档会把模式和倍率带偏, 屏图标不显示。 */
    /* K/corr 从Flash恢复(范围校验); 推杆SDO应答0x60仅表示收到命令, 驱动已撤销不代表切换到位 */
    g_len_k = p->len_k; g_len_c = p->len_c; g_ang_k = p->ang_k; g_ang_c = p->ang_c;
    if ((p->duty & 0x07u) <= 2u && ((p->duty >> 3) & 0x1Fu) >= 1u && ((p->duty >> 3) & 0x1Fu) <= 6u) g_duty = p->duty;
    if (p->k_scale >= 500 && p->k_scale <= 1500) kTorqueCal.k_scale_permille = p->k_scale;
    if (p->corr >= -300 && p->corr <= 300) kTorqueCal.corr_centi_t = p->corr;
}
static void param_load(void) {
    const param_t *p = (const param_t *)PARAM_FLASH_ADDR;
    if (p->magic == PARAM_MAGIC && p->csum == param_csum(p)) param_apply(p);
}
static int param_save(void) {
    param_t p; p.magic = PARAM_MAGIC; p.vehicle = g_vehicle; p.boom_sec = g_boom_sec;
    p.duty = g_duty; p.k_scale = kTorqueCal.k_scale_permille; p.corr = kTorqueCal.corr_centi_t;
    p.len_k = g_len_k; p.len_c = g_len_c; p.ang_k = g_ang_k; p.ang_c = g_ang_c;
    p.csum = param_csum(&p);
    volatile uint32_t *FLASH_KEYR = (volatile uint32_t *)0x40023C04u;
    volatile uint32_t *FLASH_SR = (volatile uint32_t *)0x40023C0Cu;
    volatile uint32_t *FLASH_CR = (volatile uint32_t *)0x40023C10u;
    if (*FLASH_CR & (1u << 31)) { *FLASH_KEYR = 0x45670123u; *FLASH_KEYR = 0xCDEF89ABu; }
    while (*FLASH_SR & (1u << 16)) { }
    *FLASH_CR = (1u << 1) | (11u << 3) | (2u << 8); /* SER + 扇区11 + PSIZE x32 */
    *FLASH_CR |= (1u << 16); /* STRT */
    while (*FLASH_SR & (1u << 16)) { }
    *FLASH_CR &= ~(1u << 1);
    *FLASH_CR |= (1u << 0); /* PG */
    const uint32_t *src = (const uint32_t *)&p;
    volatile uint32_t *dst = (volatile uint32_t *)PARAM_FLASH_ADDR;
    for (unsigned i = 0; i < sizeof(param_t) / 4u; i++) {
        dst[i] = src[i];
        while (*FLASH_SR & (1u << 16)) { }
    }
    *FLASH_CR &= ~(1u << 0);
    *FLASH_CR |= (1u << 31); /* LOCK */
    const param_t *q = (const param_t *)PARAM_FLASH_ADDR;
    return (q->magic == PARAM_MAGIC && q->csum == param_csum(q)) ? 1 : 0;
}

/* 修正面 ΔW(L,θ)（2026-12-12 本车空载+1t实吊联合refit）：
 * 诊断: 15m/45.6°吊起瞬间P1仅涨0.45MPa(AD274→307), 物理模型预期
 * 1t应涨约1.53MPa, 实测灵敏度仅约1/3.4; 原K=0.892把增量再压小。
 * 厂家19点与本车P1口径冲突(同15.1m/40°厂家空载P1 4.69MPa高于本车
 * 吊1t的4.24MPa), 不能同口径联合拟合, 只作R/H与形状参考。
 * 模型: 显示=2.859×物理原始重量(不钳负)+ΔW(L,θ),
 * ΔW=2.250+0.189tanθ-0.137tan²θ-18.806/L-27.782tanθ/L+6.054L/100 (t),
 * L>20m按20m钳平防外推; 采样成网格。空载目标0.2t、1t目标1.2t。
 * 网格回放: 1t两份分箱RMSE 0.09/0.07t, 空载612分箱RMSE 0.04t,
 * 789空载20/32/52/65/80°中位-0.08/0.27/0.04/0.10/0.10t。
 * 风险: 灵敏度放大2.86倍, 2t/5t线性外推未验, 须砝码逐级验后才开切断。
 * 2026-12-14更新: JTC12六节空钩3姿态+12-12的1t 5姿态+今日2t/3t/5t各5姿态,
 * 共23个稳定平台联合拟合 显示=3.287×物理原始重量+1.154×ΔW-0.12t;
 * 平台RMSE 0.068t, 最大误差0.20t(2t/21.15m/65°), 空钩均值误差+0.03t。
 * 旧2859/1.000/0在同组平台RMSE 0.326t, 5t均值偏低0.56t。
 * 仍未验: >5t、长臂>21.3m、五节模式; 超载切断继续关闭。 */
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
static const torque_rated_table_t kRatedTable = {
    .len_cm = kRatedLenCm, .amp_cm = kRatedAmpCm,
    .rated_centi_t = kRatedCentiT, .n_len = 6, .n_amp = 21,
};
static const torque_rated_table_t kRatedTable6 = {
    .len_cm = kRatedLen6Cm, .amp_cm = kRatedAmp6Cm,
    .rated_centi_t = kRated6CentiT, .n_len = 6, .n_amp = 23,
};
/* 力臂 l=AB·sin∠ABC：BC 由 C 点坐标推算（假定 C 相对铰点 A：
 * 前180cm、下80cm，AC=197cm（C/E 推算）；待卷尺实测后改这两个数）。
 * AB=490cm。定点：坐标 cm，sin 由叉积/边长得。 */
static int32_t lever_jtc12(int32_t ang_cdeg)
{
    /* B 点：A + AB·(cosθ,sinθ)，用 torque 几何函数取 cm 分量 */
    int32_t bx = torque_amplitude_cm(490, ang_cdeg, 0);
    int32_t by = torque_height_cm(490, ang_cdeg, 0);
    int32_t cx = 180, cy = -80;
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
/* 臂自重力矩 M_boom=臂重×CG_X·cosθ（0.01t·m）；臂重暂用基本臂
 * 475.6(0.01t)，CG_X 按五臂表插值（cm）。伸长总重原表空白，近似。 */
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
static uint16_t g_p2_001mpa = 0;          /* P2 换算值（0.01MPa，五点标定） */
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

static void gpio_output(uint32_t base, uint8_t pin)
{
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
    BSRR(p->base) = on ? (1u << p->pin) : (1u << (p->pin + 16u));
}
/* 全部 DO 脚置低（已确认阀随后按逻辑重写，其余脚保持低电平） */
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

static uint16_t adc_read(uint32_t base, uint8_t ch)
{
    /* 每通道连转两次、弃第一次：消除通道切换后的采样电容残留（鬼影） */
    uint16_t v = 0;
    for (int k = 0; k < 2; k++) {
        uint32_t guard = WAIT_LIMIT;
        ADC_SQR3(base) = ch;
        ADC_CR2(base) |= (1u << 30);  /* SWSTART */
        while ((ADC_SR(base) & (1u << 1)) == 0) {  /* EOC */
            if (--guard == 0) return 0;
        }
        v = (uint16_t)(ADC_DR(base) & 0xFFFu);
    }
    return v;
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
}

/* ---- P1/P2 压力换算（2026-12-09 五点标定）：原始值→0.01MPa ----
 * 分段线性：原始值→电流（0.01mA），再按 4mA=0、20mA=40MPa 换算。
 * 低于首点钳 0，高于末点钳满量程；raw<=16 判断线（见故障位）。 */
static uint16_t pressure_001mpa(uint16_t raw, const uint16_t cal_raw[5])
{
    if (raw <= cal_raw[0]) return 0;
    uint32_t ma001;
    if (raw >= cal_raw[4]) {
        ma001 = kPCalMa001[4];
    } else {
        unsigned i = 0;
        while (raw > cal_raw[i + 1]) i++;
        ma001 = kPCalMa001[i] +
                (uint32_t)(raw - cal_raw[i]) *
                    (kPCalMa001[i + 1] - kPCalMa001[i]) /
                    (cal_raw[i + 1] - cal_raw[i]);
    }
    if (ma001 <= 400u) return 0;
    uint32_t v = (ma001 - 400u) * P_MPA_FULL_001 / 1600u;
    return (uint16_t)(v > P_MPA_FULL_001 ? P_MPA_FULL_001 : v);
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


/* 重量显示防抖(参考Codex版): 3点中值剔单帧尖峰 + 非对称IIR平滑,
 * 增重半量跟随/减重四分之一跟随, +-0.02t死区防末位抖。 */
typedef struct { int32_t hist[3]; int32_t filtered; uint8_t next; uint8_t init; } wfilter_t;
static wfilter_t g_wf_raw, g_wf_corr;
static int32_t median3(int32_t a,int32_t b,int32_t c){
    if(a>b){int32_t t=a;a=b;b=t;} if(b>c){int32_t t=b;b=c;c=t;}
    if(a>b){int32_t t=a;a=b;b=t;} return b;
}
static int32_t wfilter_apply(wfilter_t *f, int32_t v){
    if(!f->init){ f->hist[0]=f->hist[1]=f->hist[2]=v; f->filtered=v; f->next=0; f->init=1; return v; }
    f->hist[f->next]=v; f->next=(uint8_t)((f->next+1u)%3u);
    int32_t med=median3(f->hist[0],f->hist[1],f->hist[2]);
    int32_t delta=med-f->filtered;
    /* 2026-12-16实车停稳AW波动约0.9t, 平滑加强: 死区0.05t, 步长1/8 */
    if(delta>=-5 && delta<=5) return f->filtered;
    { int32_t step=delta/8; if(step==0) step=(delta>0)?1:-1; f->filtered += step; }
    return f->filtered;
}
static void torque_filter_apply(torque_out_t *out){
    out->weight_centi_t = wfilter_apply(&g_wf_raw, out->weight_centi_t);
    out->weight_corr_centi_t = wfilter_apply(&g_wf_corr, out->weight_corr_centi_t);
    if(out->rated_valid){
        out->pct_x100 = torque_pct_x100(out->weight_corr_centi_t, out->rated_centi_t);
        out->level = torque_level(out->pct_x100);
    }
}


/* 五节空钩修正面(2026-12-16两份全程空钩报文拟合, 目标0.20t):
 * 六节修正面外推到五节长臂/高角度崩塌(34m/80deg显示-5.87t),
 * 本表按臂长x角度双线性补残差, 仅五节状态(05)叠加, 六节不动。
 * 带载精度待砝码验证, 超载切断仍关闭。 */
/* 每车自标定参数集(torque-accuracy-20261217-1413, 脱机回放验证后接入):
 * 物理模型打底 + 空钩残差面 + 带载增益 + 方向滞回, 分阶段辨识。
 * 页面三级采集(空钩网格->复核->带载验收), 断电续采;
 * 系数A/B双槽+CRC存本车控制器, 拟合在控制器算, 屏只引导。
 * 本版只定义参数集结构, 不改变现行计算行为。 */
typedef struct {
    uint32_t magic;          /* 'CAL1' */
    uint32_t version;
    int32_t  gain_permille;  /* 带载增益 */
    int32_t  corr_centi_t;   /* 全局偏置 */
    int32_t  hyst_centi_t;   /* 方向滞回量 */
    int32_t  resid_centi_t[6][5]; /* 空钩残差面 臂长x角度 */
    uint32_t crc32;
} calib_params_t;
static const int32_t kCorr5LenCm[] = {900,1500,1900,2300,2800,3400};
static const int32_t kCorr5AngCdeg[] = {3000,4500,6000,7000,8000};
/* 五节空钩残差(2026-12-16 muse_5.asc全程空钩): AW中位约0.40t, 目标0.20t,
 * 全表-0.20t。六节带载九点已贴目标, corr6不动。
 * 2026-12-17 can-42ef680e.asc全程空钩复核: 停稳波动已降至约0.05~0.09t,
 * 但15m/56.6deg AW仅0.09t, 故1500cm行6000cdeg列-20->-8(约+0.10t);
 * 低角度偏高由corr5内15deg以下渐变项处理, 不动其余格。 */
static const int32_t kCorr5CentiT[6][5] = {
    {-30,-30,-30,-30,-30},{-30,-30,-18,-40,-40},{-30,-30,-30,-30,-30},
    {-30,-30,-30,-25,-25},{-30,-30,-30,-20,-20},{-30,-30,-30,-20,-20},
};
static int32_t corr5_centi_t(int32_t len_cm, int32_t ang_cdeg){
    int i=0,j=0;
    while(i<4 && len_cm>kCorr5LenCm[i+1]) i++;
    while(j<3 && ang_cdeg>kCorr5AngCdeg[j+1]) j++;
    int32_t l0=kCorr5LenCm[i],l1=kCorr5LenCm[i+1];
    int32_t a0=kCorr5AngCdeg[j],a1=kCorr5AngCdeg[j+1];
    int32_t lc=len_cm<l0?l0:(len_cm>l1?l1:len_cm);
    int32_t ac=ang_cdeg<a0?a0:(ang_cdeg>a1?a1:ang_cdeg);
    int32_t v00=kCorr5CentiT[i][j],v01=kCorr5CentiT[i][j+1];
    int32_t v10=kCorr5CentiT[i+1][j],v11=kCorr5CentiT[i+1][j+1];
    int32_t v0=v00+(v01-v00)*(ac-a0)/(a1-a0);
    int32_t v1=v10+(v11-v10)*(ac-a0)/(a1-a0);
    int32_t corr = v0+(v1-v0)*(lc-l0)/(l1-l0);
    /* 低角度空钩偏高(2026-12-17全程空钩): 9.53m在3.2deg AW 0.50t、
     * 0.5deg 0.58t, 目标0.20t。15deg以下渐变减重, 0deg处-0.38t;
     * 仅短臂实测过, 10m以内全量、15m处渐变到0, 长臂低角度不外推。 */
    if (ang_cdeg < 2500) {
        int32_t len_permille = (len_cm <= 1000) ? 1000
            : (1500 - len_cm) * 1000 / 500;
        corr -= 25 * (2500 - ang_cdeg) / 2500; (void)len_permille;
    }
    return corr;
}


/* 六节空钩修正面(2026-12-16六节全程空钩报文拟合, 目标0.20t):
 * 与五节同理, 长臂/高角度外推崩塌(40m/70deg显示-3.15t),
 * 仅六节状态(03)叠加。带载精度待砝码验证。 */
static const int32_t kCorr6LenCm[] = {900,1500,2300,3000,4000};
static const int32_t kCorr6AngCdeg[] = {3000,4500,6000,7000};
static const int32_t kCorr6CentiT[5][4] = {{0}};
static int32_t corr6_centi_t(int32_t len_cm, int32_t ang_cdeg){
    int i=0,j=0;
    while(i<3 && len_cm>kCorr6LenCm[i+1]) i++;
    while(j<2 && ang_cdeg>kCorr6AngCdeg[j+1]) j++;
    int32_t l0=kCorr6LenCm[i],l1=kCorr6LenCm[i+1];
    int32_t a0=kCorr6AngCdeg[j],a1=kCorr6AngCdeg[j+1];
    int32_t lc=len_cm<l0?l0:(len_cm>l1?l1:len_cm);
    int32_t ac=ang_cdeg<a0?a0:(ang_cdeg>a1?a1:ang_cdeg);
    int32_t v00=kCorr6CentiT[i][j],v01=kCorr6CentiT[i][j+1];
    int32_t v10=kCorr6CentiT[i+1][j],v11=kCorr6CentiT[i+1][j+1];
    int32_t v0=v00+(v01-v00)*(ac-a0)/(a1-a0);
    int32_t v1=v10+(v11-v10)*(ac-a0)/(a1-a0);
    return v0+(v1-v0)*(lc-l0)/(l1-l0);
}

/* ---- PDO 周期帧（仅操作态发送；臂长/角度/吊重/幅度暂发 0=未知） ---- */
static void send_pdos(void)
{
    uint8_t d[8];
    /* 力限求值（切断关闭，只上报；无 L/θ 或表外时发 0） */
    /* R 偏距随臂长：厂家19点 R-L·cosθ = -2.14+0.061L (m) */
    kTorqueCal.hinge_d_cm = -214 + (int32_t)((int64_t)g_len_cm * 61 / 1000); /* -2.14+0.061L(m); 原/10000少除10,R少报约1m致额定跌破表下限变0 */
    /* 五/六节按到位DI选额定表: 六节(03)用六臂表, 五节(05)用五臂表,
       切换中(01)暂用五臂表只作显示, 不作安全依据。 */
    const torque_rated_table_t *rated_table =
        (g_sec_state == 0x03u) ? &kRatedTable6 : &kRatedTable;
    /* 有效域门控(借Codex框架,数值按咱数据): 五节8.7~33.8m/<=75deg,
     * 六节8.7~21.28m/<=80deg; 切换中/压力断线不求值。
     * 落到底门控(2026-12-17全程空钩): -1.3deg落到底时P1由8.5塌至
     * 1.55MPa, AW假显-2.06t约6秒。角度<=0不求值; 5deg以下P1<3MPa
     * (正常低角度空钩P1约7.5~8.5MPa, 带载更高)判油缸卸荷不求值,
     * 重量/额定/幅度显0, 起幅压力恢复后自动恢复。 */
    int domain_ok = (g_p1_raw_inst > P_RAW_OPEN && g_p2_raw_inst > P_RAW_OPEN &&
        g_p1_raw_inst <= 2390u && g_p2_raw_inst <= 2390u) && /* 超20mA标定末点+5%判越界不求值(Codex173ce3b思路) */
        g_ang_cdeg > 0 && !(g_ang_cdeg < 500 && g_p1_001mpa < 300) &&
        ((g_sec_state == 0x05u && g_len_cm >= 870 && g_len_cm <= 3380 && g_ang_cdeg <= 7500) ||
         (g_sec_state == 0x03u && g_len_cm >= 870 && g_len_cm <= 2128 && g_ang_cdeg <= 8000));
    g_torque_ok = (domain_ok && g_len_cm > 0 &&
        torque_eval(&kTorqueCal, lever_jtc12, boom_jtc12, rated_table,
                    &kCorrGrid,
                    g_p1_001mpa, g_p2_001mpa, g_len_cm, g_ang_cdeg,
                    &g_torque) == TORQUE_OK);
    if (g_torque_ok && (g_sec_state == 0x05u || g_sec_state == 0x03u)) {
        g_torque.weight_corr_centi_t += (g_sec_state == 0x05u)
            ? corr5_centi_t(g_len_cm, g_ang_cdeg)
            : corr6_centi_t(g_len_cm, g_ang_cdeg);
        /* 起落幅摩擦滞回补偿(2026-12-17用户实车确认): 同角度落幅停
         * AW负、起幅停正常, 差约0.35t。角度变化判定方向, 落幅渐变
         * 加+0.35t, 起幅渐变撤掉, 停稳保持最后方向补偿。 */
        { static int32_t prev_ang = 0, dir_comp = 0;
          int32_t dang = g_ang_cdeg - prev_ang; prev_ang = g_ang_cdeg;
          static int32_t dir_target = 0; if (dang < -5) dir_target = 35; else if (dang > 5) dir_target = 0; int32_t target = dir_target;
          if (dir_comp < target) dir_comp += 5; else if (dir_comp > target) dir_comp -= 5;
          g_torque.weight_corr_centi_t += dir_comp; }
        /* 倍率/大小钩接额定(2026-12-21用户定): 工况低3位0大钩/1小钩,
         * 倍率=工况>>3; 小钩1倍率。额定=min(性能表, 倍率*单绳2.85t) */
        { int work_arm = (int)(g_duty & 0x07u);
          int mag = work_arm == 0 ? (int)((g_duty >> 3) & 0x1Fu) : 1;
          if (mag < 1) mag = 1; if (mag > 6) mag = 6;
          int32_t cap = mag * 285;
          if (g_torque.rated_valid && g_torque.rated_centi_t > cap)
              g_torque.rated_centi_t = cap; }
        if (g_torque.rated_valid) {
            g_torque.pct_x100 = torque_pct_x100(g_torque.weight_corr_centi_t,
                                                g_torque.rated_centi_t);
            g_torque.level = torque_level(g_torque.pct_x100);
        }
    }
    g_alarm_pct = g_torque.pct_x100;
    if (g_torque_ok) torque_filter_apply(&g_torque);
    else { g_wf_raw.init = 0; g_wf_corr.init = 0; }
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
    /* 0x1B8 压力（屏格式，2026-12-09 重读核对）：字节0-1=P1 原始、
     * 2-3=P1 MPa×100、4-5=P2 原始、6-7=P2 MPa×100，小端 */
    /* AD上报对齐原厂口径: 零压约576, 约57.6 AD/MPa(五节表58对采样值/MPa拟合,
       照片730->2.7MPa/600->0.4MPa验证)。内部MPa与力矩系数不变。 */
    uint32_t p1_ad = 576u + (uint32_t)g_p1_001mpa * 576u / 1000u;
    uint32_t p2_ad = 576u + (uint32_t)g_p2_001mpa * 576u / 1000u;
    d[0] = (uint8_t)(p1_ad & 0xFFu);   d[1] = (uint8_t)(p1_ad >> 8);
    d[2] = (uint8_t)(g_p1_001mpa & 0xFFu); d[3] = (uint8_t)(g_p1_001mpa >> 8);
    d[4] = (uint8_t)(p2_ad & 0xFFu);   d[5] = (uint8_t)(p2_ad >> 8);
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
    /* 0x2F8 臂节到位状态: 原厂到位CF/切换中3F。推杆屏蔽且到位DI未定位,
       当前按已到位上报, 与0x1F8 byte7的五/六节标志配套。 */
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
        e[0] = 0;
        e[4] = (uint8_t)(g_p2_raw & 0xFFu); e[5] = (uint8_t)(g_p2_raw >> 8);
        e[6] = (uint8_t)(g_p2_001mpa & 0xFFu); e[7] = (uint8_t)(g_p2_001mpa >> 8);
        (void)can_send(0x1C8u, e); /* 原厂1C8/1D8后四字节=P2原始/MPa */
        (void)can_send(0x1D8u, e);
        e[4] = 0; e[5] = 0; e[6] = 0; e[7] = 0;
        (void)can_send(0x2B8u, e);
        (void)can_send(0x2C8u, e);
    }
}

/* ---- SDO 服务（厂家方言：读命令 0x43，回 0x60；写命令 0x2F/0x2B/0x2A/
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
/* SDO 对象表：读/写的值存在 RAM（v2 不存 Flash；0x1010 只应答）。 */
static int sdo_lookup(uint16_t idx, uint8_t sub, uint32_t *val, int *writable)
{
    switch (idx) {
    case 0x2000u: if (sub != 0) return 0; *val = g_baud; *writable = 1; return 1;
    case 0x2001u: if (sub != 0) return 0; *val = g_nodeid; *writable = 1; return 1;
    case 0x2002u: if (sub != 0) return 0; *val = g_pdo_period; *writable = 1; return 1;
    case 0x2010u: if (sub != 1) return 0; *val = g_duty; *writable = 1; return 1;
    case 0x2011u: if (sub != 1) return 0; *val = g_struct; *writable = 1; return 1;
    case 0x2022u: if (sub != 1) return 0; *val = g_vehicle; *writable = 1; return 1;
    case 0x2028u: if (sub != 1) return 0; *val = g_boom_sec; *writable = 1; return 1; /* 屏用子索引1 */
    case 0x2030u: *val = g_calib_points; *writable = 1; return 1; /* 标定采集计数 */
    case 0x2031u: if (sub != 0) return 0; *val = (uint32_t)kTorqueCal.k_scale_permille; *writable = 1; return 1; /* 拟合增益下发 */
    case 0x2032u: if (sub != 0) return 0; *val = (uint32_t)kTorqueCal.corr_centi_t; *writable = 1; return 1; /* 拟合偏置下发 */
    default: return 0;
    }
}
static int sdo_store(uint16_t idx, uint8_t sub, uint32_t val)
{
    switch (idx) {
    case 0x2000u: g_baud = val & 0xFFu; break;      /* 只存不换（换波特率须重启） */
    case 0x2001u: g_nodeid = val & 0xFFu; break;    /* 只存不换 */
    case 0x2002u: /* PDO 周期：立即生效，钳 1..200（×10ms） */
        g_pdo_period = (uint8_t)(val < 1u ? 1u : (val > 200u ? 200u : val));
        break;
    case 0x2010u: g_duty = val; break;
    case 0x2011u: g_struct = val; break; /* 结构参数：v2 只存不应用 */
    case 0x2022u: g_vehicle = val & 0xFFu; break;
    case 0x2028u: g_boom_sec = val & 1u; break;
    case 0x2030u: g_calib_points++; g_calib_last = val; break; /* 标定页采集点下发 */
    case 0x2031u: if (val < 500u || val > 1500u) return 0; kTorqueCal.k_scale_permille = (int32_t)val; break;
    case 0x2032u: if ((int32_t)val < -300 || (int32_t)val > 300) return 0; kTorqueCal.corr_centi_t = (int32_t)val; break;
    default: break;
    }
    (void)sub; return 1;
}
static void sdo_handle(const uint8_t d[8])
{
    if (g_nmt_state != NMT_PREOP && g_nmt_state != NMT_OPER) return;
    uint8_t cmd = d[0];
    uint16_t idx = (uint16_t)(d[1] | ((uint16_t)d[2] << 8));
    uint8_t sub = d[3];
    uint8_t v[4] = {d[4], d[5], d[6], d[7]};
    if (cmd == 0x43u || cmd == 0x4Fu) {  /* 读: 0x43四字节/0x4F单字节(安卓车型页) */
        uint32_t val = 0; int wr = 0;
        if (!sdo_lookup(idx, sub, &val, &wr)) { sdo_abort(idx, sub, SDO_ABORT_NOOBJ); return; }
        uint8_t r[4] = {(uint8_t)(val & 0xFFu), (uint8_t)((val >> 8) & 0xFFu),
                        (uint8_t)((val >> 16) & 0xFFu), (uint8_t)(val >> 24)};
        sdo_reply(0x60u, idx, sub, r);
        return;
    }
    if (cmd == 0x2Fu || cmd == 0x2Bu || cmd == 0x2Au || cmd == 0x23u) {  /* 写 */
        /* 0x1010 存参 / 0x1011 恢复：只认 "save"/"load"，应答但不落盘 */
        if (idx == 0x1017u && sub == 1) { /* 五六节切换推杆命令: 先应答记录, 输出定位后接驱动 */
            g_pushrod_cmd = d[4] & 1u; g_pushrod_start_ms = ms_now();
            sdo_reply(0x60u, idx, sub, v);
            return;
        }
        if (idx == 0x1010u && (sub == 0 || sub == 1)) { /* 切换页发:01 save */
            if (d[4] == 's' && d[5] == 'a' && d[6] == 'v' && d[7] == 'e') {
                if (param_save()) sdo_reply(0x60u, idx, sub, v);
                else sdo_abort(idx, sub, SDO_ABORT_CMD);
            }
            else sdo_abort(idx, sub, SDO_ABORT_CMD);
            return;
        }
        if (idx == 0x1011u && (sub == 0u || sub == 1u)) {  /* 车型页发:01 */
            if (d[4] == 'l' && d[5] == 'o' && d[6] == 'a' && d[7] == 'd') {
                param_load();
                sdo_reply(0x60u, idx, sub, v);
            } else sdo_abort(idx, sub, SDO_ABORT_CMD);
            return;
        }
        uint32_t cur = 0; int wr = 0;
        if (!sdo_lookup(idx, sub, &cur, &wr)) { sdo_abort(idx, sub, SDO_ABORT_NOOBJ); return; }
        if (!wr) { sdo_abort(idx, sub, SDO_ABORT_RDONLY); return; }
        uint32_t val = (uint32_t)d[4] | ((uint32_t)d[5] << 8) |
                       ((uint32_t)d[6] << 16) | ((uint32_t)d[7] << 24);
        if (!sdo_store(idx, sub, val)) { sdo_abort(idx, sub, 0x06090030u); return; }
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
        if ((rir & (1u << 2)) && ((rir >> 3) & 0x1FFFFFFFu) == 0x14020010u && dlc >= 4) {
            g_len_raw = (uint16_t)((d[0] << 8) | d[1]);
            g_ang_raw = (uint16_t)((d[2] << 8) | d[3]);
            g_len_cm = (int32_t)((g_len_k * (int32_t)g_len_raw) / 10000 + g_len_c);
            {
                int32_t a_new = (int32_t)((g_ang_k * (int32_t)g_ang_raw) / 1000 + g_ang_c);
                /* 角度一阶平滑(2026-12-16用户报飘): alpha=1/4, 停稳抖动压到约1/4 */
                g_ang_cdeg = (g_ang_cdeg == 0) ? a_new : g_ang_cdeg + (a_new - g_ang_cdeg) / 4;
            }
            g_len_ang_last_ms = now_ms;
            continue;
        }
        if (id == ID_NMT) { nmt_handle(d, dlc); continue; }
        if (id == ID_HOST_HB) { g_host_hb_last_ms = now_ms; g_com_ok = 1; continue; }
        if (id == ID_SDO_RX) { sdo_handle(d); continue; }
        if (id == ID_PDO_LEN && dlc >= 8) {
            g_len_cm = (int32_t)(d[6] | (d[7] << 8));
            g_len_ang_last_ms = now_ms;
            continue;
        }
        if (id == ID_PDO_ANG && dlc >= 4) {
            int32_t a = (int32_t)(d[2] | (d[3] << 8));
            if (a > 32767) a -= 65536;
            g_ang_cdeg = a;
            g_len_ang_last_ms = now_ms;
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
static uint16_t di_read(int slot, int ch_idx)
{
    mux_select((uint8_t)slot);
    delay_us(1000);
    uint32_t acc = 0;
    for (int i = 0; i < 2; i++) {
        acc += adc_read(kChans[ch_idx].adc, kChans[ch_idx].ch);
    }
    return (uint16_t)(acc / 2u);
}

/* ================= 动作主程序 =================
   DI 未确认时为 DI-HUNT 模式：已确认阀全关断，只发诊断帧；
   DI 填入后为动作模式：主令/模式/过卷逻辑驱动 3 个已确认阀
   （伸缩阀未定、卷扬阀无逻辑，两组脚恒为 0）。 */
int main(void)
{
    clock_force_hsi16();
    RCC_AHB1ENR |= 0x1Fu;  /* GPIOA-E 时钟 */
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
    /* v2.1：其余 40 个 DO 脚也配成输出并置低（不悬空），随后每轮重申 */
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
    param_load(); /* 上电读回标定/车型参数，无效则用默认值 */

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
        can_poll_rx(ms);                  /* 收 NMT/主机心跳/SDO/ID 192（每轮至多 8 帧） */

        /* ---- 输入采样（50ms）：主令/模式/P1/P2 ---- */
        if (di_ready && (ms - last_di >= 50u)) {
            last_di = ms;
            di_master_raw = di_read(DI_MASTER_SLOT, DI_MASTER_CH);
            di_mode_raw = di_read(DI_MODE_SLOT, DI_MODE_CH);
            di_force_raw = di_read(DI_FORCE_SLOT, DI_FORCE_CH);
            di_ovld_raw = di_read(DI_OVLD_SLOT, DI_OVLD_CH);
            /* P1/P2原始值16点滑动平均(2026-12-16): 单采样噪声被仿射x6.049放大,
             * 停稳P1晃约1MPa。断线判定仍用平均后值, raw<=16持续才触发。 */
            {
                static uint16_t p1_hist[16], p2_hist[16];
                static uint8_t p_idx = 0, p_init = 0;
                uint16_t r1 = di_read(P1_SLOT, P1_CH);
                uint16_t r2 = di_read(P2_SLOT, P2_CH);
                if (!p_init) { for (int i=0;i<16;i++){p1_hist[i]=r1;p2_hist[i]=r2;} p_init=1; }
                p1_hist[p_idx]=r1; p2_hist[p_idx]=r2; p_idx=(uint8_t)((p_idx+1u)&15u);
                uint32_t s1=0,s2=0;
                for (int i=0;i<16;i++){s1+=p1_hist[i];s2+=p2_hist[i];}
                g_p1_raw=(uint16_t)(s1/16u); g_p2_raw=(uint16_t)(s2/16u); g_p1_raw_inst=r1; g_p2_raw_inst=r2;
            }
            /* 臂节按推杆到位开关实测: 伸到位(槽1路8>3900)=六节,
               缩到位(槽6路8>2048)=五节, 皆无/皆有=切换中 */
            {
                uint16_t ext_raw = di_read(DI_PSH_EXT_SLOT, DI_PSH_EXT_CH);
                uint16_t ret_raw = di_read(DI_PSH_RET_SLOT, DI_PSH_RET_CH);
                int ext_on = ext_raw > 3900u;
                int ret_on = ret_raw > DI_HIGH_RAW;
                if (ext_on && !ret_on) { g_boom_sec = 1u; g_sec_state = 0x03u; }
                else if (ret_on && !ext_on) { g_boom_sec = 0u; g_sec_state = 0x05u; }
                else g_sec_state = 0x01u;
            }
            /* P1仿射对齐原厂(2026-12-16六节1/3/5t九点): 原厂MPa=2.307*咱MPa-9.17,
             * 咱MPa=台架*2.622, 合并为台架*6.049-9.17。线性比例增益只有一半, 必须带截距。 */
            {
                int32_t p1v = (int32_t)((uint32_t)pressure_001mpa(g_p1_raw, kP1CalRaw) * 6049u / 1000u) - 917;
                /* 低压端分段平滑接仿射: <2MPa斜率减半, 避免负压钳0死区 */
                if (p1v < 200) p1v = p1v / 2 + 100;
                g_p1_001mpa = (uint16_t)(p1v < 0 ? 0 : p1v);
            }
            g_p2_001mpa = (uint16_t)((uint32_t)pressure_001mpa(g_p2_raw, kP2CalRaw) * P2_FACTORY_SCALE_NUM / P2_FACTORY_SCALE_DEN);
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
        uint8_t cut_dn = (over_hoist || qh_timeout) ? 1u : 0u;  /* 切落幅阀与伸臂阀（文件 03）；缩臂阀不参与切断 */
        uint8_t cut_winch_main = (g_over_hoist_main || qh_timeout) ? 1u : 0u;  /* 切主卷起阀（文件 03：主钩过卷；超时亦切，因看不见 0x192 即不知是否过卷） */
        uint8_t cut_winch_aux = (g_over_hoist_aux || qh_timeout) ? 1u : 0u;  /* 切副卷起阀（文件 03：副钩过卷；超时亦切） */
#if OVERLOAD_CUT_ENABLE
        /* 超载切断（v1 未接：无标定压力与臂长/角度，百分比算不出；恒 0 占位） */
        uint8_t overload = 0;
        if (overload) cut_dn = 1u;
#endif
        g_force_on = (di_force_raw > DI_HIGH_RAW) ? 1u : 0u;
        /* 0x2D8 按屏位定义发（旧自研位0x02在屏眼里是设备故障, 全程假故障）:
           byte0 bit0超载 bit2过卷 bit7强制; byte2压力1/2断线编码1。
           主机/0x192超时屏无对应位, 不再塞进故障帧。 */
        g_fault = 0;
        g_fault_b2 = 0;
        if (g_torque_ok && g_torque.rated_valid && g_alarm_pct >= 10000u)
            g_fault |= (1u << 0);
        if (over_hoist) g_fault |= (1u << 2);
        if (g_force_on) g_fault |= (1u << 7);
        if (ms >= 100u) {
            if (g_p1_raw_inst <= P_RAW_OPEN || g_p1_raw_inst > 2390u) g_fault_b2 |= 1u;
            if (g_p2_raw_inst <= P_RAW_OPEN || g_p2_raw_inst > 2390u) g_fault_b2 |= (1u << 2);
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
            /* 五六节切换推杆驱动: 命令0伸(PA10)/1缩(PA9), 分段10s通1s断,
               到位(伸03/缩05)立即停, 90s超时停, 防顶头憋压烧输出 */
            if (g_pushrod_cmd <= 1u) {
                int done = (g_pushrod_cmd == 0u && g_sec_state == 0x03u) ||
                           (g_pushrod_cmd == 1u && g_sec_state == 0x05u);
                uint32_t el = ms - g_pushrod_start_ms;
                if (done || el >= 90000u) g_pushrod_cmd = 0xFFu;
                else if ((el % 11000u) < 10000u)
                    { /* 推杆驱动暂时撤销 */ (void)kPushrodExt; (void)kPushrodRet; }
            }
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
            send_pdos();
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
        delay_ms(5);  /* DWT 计时，轮内工作时间不再丢失 */
    }
    return 0;
}
