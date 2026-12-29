// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <main/defs.hpp>

namespace krnl
{
	// ISR Mappings

	// ISR Range: 0-255(0x00-0xFF)

	// ISRs 0-31(0x00-0x1F): CPU Exceptions, mustn't be overriden

	// ISRs 32-127(0x20-0x7F): Reserved for IRQs
	constexpr uint8_t IRQ_BASE = 0x20;
	constexpr uint8_t IRQ_COUNT = 0x60;

	// ISRs 128-175(0x80-0xAF): Reserved for software
	// ISR 0x80: Reserved for syscalls
	constexpr uint8_t ISR_SYSCALL = 0x80;

	// ISR 0x81: Reserved for the LAPIC Timer
	constexpr uint8_t ISR_LAPIC_TIMER = 0x81;

	// ISRs 176-239(0xB0-0xEF): Reserved for MSI/MSI-X interrupts

	// ISR 208(0xD0): LP Command priority 1 handler
	constexpr uint8_t ISR_LP_COMMAND_P1 = 0xD0;

	// ISR 224(0xE0): LP Command priority 2 handler
	constexpr uint8_t ISR_LP_COMMAND_P2 = 0xE0;

	// ISR 240(0xF0): LP Command priority 3 handler
	constexpr uint8_t ISR_LP_COMMAND_P3 = 0xF0;

	// ISR 255(0xFF): Spurious interrupt handler
	constexpr uint8_t ISR_SVR = 0xFF;
}