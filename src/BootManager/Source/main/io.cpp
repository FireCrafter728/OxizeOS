// SPDX-License-Identifier: GPL-3.0-or-later

#include <main/io.hpp>
#include <stdio.hpp>

void HaltSystem()
{
	printf("System halted\r\n");
	HaltSystemImpl();
}