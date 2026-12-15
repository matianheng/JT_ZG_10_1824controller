/* 主控芯片 2026-12-05 用户确认：APM32F407VGT6（极海半导体 Geehy），
   Cortex-M4F、1MB Flash、192KB SRAM（主 SRAM 128KB@0x20000000 + CCM 64KB@0x10000000，未用 CCM）、LQFP100，
   与 STM32F407VGT6 引脚/寄存器兼容。规格书 V1.1 处理器行（M3/96MHz/256K/64K）为错误信息，勿引用。
   构建目标 cortex-m4 硬浮点不变（v2.11 已实车验证）。
   应用区 = 1MB - 64KB bootloader = 960KB，基址 0x08010000，勿覆盖 bootloader。
   证据见 ../chip_id_evidence_2026-12-05.md（diag_single 副本为 ../../chip_id_evidence_2026-12-05.md）。 */
ENTRY(Reset_Handler)
_estack = 0x20006538;   /* mimic：与原厂 dl1824.bin 初始栈值一致 */
MEMORY
{
  FLASH (rx)  : ORIGIN = 0x08010000, LENGTH = 960K
  RAM   (xrw) : ORIGIN = 0x20000000, LENGTH = 128K
}
SECTIONS
{
  .isr_vector : { . = ALIGN(4); KEEP(*(.isr_vector)) . = ALIGN(4); } >FLASH
  .text : { . = ALIGN(4); *(.text) *(.text*) *(.rodata) *(.rodata*) . = ALIGN(4); _etext = .; } >FLASH
  _sidata = LOADADDR(.data);
  .data : { . = ALIGN(4); _sdata = .; *(.data) *(.data*) . = ALIGN(4); _edata = .; } >RAM AT> FLASH
  .bss  : { . = ALIGN(4); _sbss = .; *(.bss) *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } >RAM
}
