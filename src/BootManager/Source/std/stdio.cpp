// SPDX-License-Identifier: GPL-3.0-or-later

#include <stdio.hpp>

#include <main/defs.hpp>
#include <main/io.hpp>
#include <PagingTables.hpp>

VOID clrscr()
{
	gSystem->ConOut->ClearScreen(gSystem->ConOut);
}

VOID e9_putc(CHAR8 c)
{
	outb(0xE9, c);
}

VOID putc(CHAR8 c)
{
	CHAR16 chr[2];
	chr[0] = (CHAR16)c;
	chr[1] = u'\0';

	gSystem->ConOut->OutputString(gSystem->ConOut, chr);
#if defined(LOG_E9)
	e9_putc(c); // For debug purposes
#endif
}

VOID wputc(CHAR16 c)
{
	CHAR16 chr[2];
	chr[0] = c;
	chr[1] = L'\0';

	gSystem->ConOut->OutputString(gSystem->ConOut, chr);
}

VOID wputs(CONST CHAR16* wstr)
{
	gSystem->ConOut->OutputString(gSystem->ConOut, wstr);
}

VOID puts(CONST CHAR8* str)
{
	while(*str)
	{
		putc(*str);
		str++;
	}
}

CONST CHAR8 HexChars[] = "0123456789abcdef";
CONST CHAR8 HexCharsUpper[] = "0123456789ABCDEF";

VOID vprintf_unsigned(UINT64 number, INT32 radix, BOOLEAN upper)
{
	CHAR8 buffer[32];
	INT32 pos = 0;

	do 
	{
		UINT64 rem = number % radix;
		number /= radix;
		buffer[pos++] = upper ? HexCharsUpper[rem] : HexChars[rem];
	} while (number > 0);

	while (--pos >= 0)
		putc(buffer[pos]);
}

VOID vprintf_signed(INT64 number, INT32 radix , BOOLEAN upper)
{
	if (number < 0)
	{
		putc('-');
		vprintf_unsigned(-number, radix, upper);
	}
	else vprintf_unsigned(number, radix, upper);
}

enum PRINTF_STATE
{
	PRINTF_STATE_NORMAL        = 0,
	PRINTF_STATE_LENGTH        = 1,
	PRINTF_STATE_LENGTH_SHORT  = 2,
	PRINTF_STATE_LENGTH_LONG   = 3,
	PRINTF_STATE_SPEC          = 4,
};

enum PRINTF_LENGHT
{
	PRINTF_LENGTH_DEFAULT      = 0,
	PRINTF_LENGTH_SHORT_SHORT  = 1,
	PRINTF_LENGTH_SHORT        = 2,
	PRINTF_LENGTH_LONG         = 3,
	PRINTF_LENGTH_LONG_LONG    = 4,
};

VOID PRINTF_ATTR(1, 2) printf(CONST CHAR8* fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	vprintf(fmt, args);
	va_end(args);
}

VOID vprintf(CONST CHAR8* fmt, va_list args)
{
	INT32 state = PRINTF_STATE_NORMAL;
	INT32 length = PRINTF_LENGTH_DEFAULT;
	INT32 radix = 10;
	BOOLEAN sign = FALSE;
	BOOLEAN number = FALSE;
	BOOLEAN upper = FALSE;

	while (*fmt)
	{
		switch (state)
		{
			case PRINTF_STATE_NORMAL:
				switch (*fmt)
				{
					case '%':   state = PRINTF_STATE_LENGTH;
								break;
					default:    putc(*fmt);
								break;
				}
				break;

			case PRINTF_STATE_LENGTH:
				switch (*fmt)
				{
					case 'h':   length = PRINTF_LENGTH_SHORT;
								state = PRINTF_STATE_LENGTH_SHORT;
								break;
					case 'l':   length = PRINTF_LENGTH_LONG;
								state = PRINTF_STATE_LENGTH_LONG;
								break;
					default:    goto PRINTF_STATE_SPEC_;
				}
				break;

			case PRINTF_STATE_LENGTH_SHORT:
				if (*fmt == 'h')
				{
					length = PRINTF_LENGTH_SHORT_SHORT;
					state = PRINTF_STATE_SPEC;
				}
				else goto PRINTF_STATE_SPEC_;
				break;

			case PRINTF_STATE_LENGTH_LONG:
				if (*fmt == 'l')
				{
					length = PRINTF_LENGTH_LONG_LONG;
					state = PRINTF_STATE_SPEC;
				}
				else goto PRINTF_STATE_SPEC_;
				break;

			case PRINTF_STATE_SPEC:
			PRINTF_STATE_SPEC_:
				switch (*fmt)
				{
					case 'c':   putc((CHAR8)va_arg(args, INT32));
								break;

					case 's':   
								puts(va_arg(args, CONST CHAR8*));
								break;

					case '%':   putc('%');
								break;

					case 'd':
					case 'i':   radix = 10; sign = TRUE; number = TRUE;
								break;

					case 'u':   radix = 10; sign = FALSE; number = TRUE;
								break;

					case 'X':	radix = 16; sign = FALSE; number = TRUE; upper = TRUE; break;
					case 'x':	radix = 16; sign = FALSE; number = TRUE;
								break;

					case 'p':
					{
						UINTN pointer = (UINTN)va_arg(args, VOID*);
						puts("0x"); // Print an extra 0x prefix before the pointer
						vprintf_unsigned(pointer, 16, TRUE);
						number = false; // do not print twice
						break;
					}

					case 'o':   radix = 8; sign = FALSE; number = TRUE;
								break;

					default:    break;
				}

				if (number)
				{
					if (sign)
					{
						switch (length)
						{
						case PRINTF_LENGTH_SHORT_SHORT:
						case PRINTF_LENGTH_SHORT:
						case PRINTF_LENGTH_DEFAULT:     vprintf_signed(va_arg(args, INT32), radix, upper);
														break;

						case PRINTF_LENGTH_LONG:        vprintf_signed(va_arg(args, INT32), radix, upper);
														break;

						case PRINTF_LENGTH_LONG_LONG:   vprintf_signed(va_arg(args, INT64), radix, upper);
														break;
						}
					}
					else
					{
						switch (length)
						{
						case PRINTF_LENGTH_SHORT_SHORT:
						case PRINTF_LENGTH_SHORT:
						case PRINTF_LENGTH_DEFAULT:     vprintf_unsigned(va_arg(args, unsigned INT32), radix, upper);
														break;
														
						case PRINTF_LENGTH_LONG:        vprintf_unsigned(va_arg(args, unsigned  INT32), radix, upper);
														break;

						case PRINTF_LENGTH_LONG_LONG:   vprintf_unsigned(va_arg(args, unsigned  INT64), radix, upper);
														break;
						}
					}
				}

				state = PRINTF_STATE_NORMAL;
				length = PRINTF_LENGTH_DEFAULT;
				radix = 10;
				sign = FALSE;
				number = FALSE;
				upper = FALSE;
				break;
		}

		fmt++;
	}
}