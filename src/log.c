#include "log.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "debug_uart.h"

static int write_character(char character)
{
    return _write(1, &character, 1);
}

static unsigned int decimal_digits(uint32_t value)
{
    static const uint32_t limits[] = {
        10u, 100u, 1000u, 10000u, 100000u,
        1000000u, 10000000u, 100000000u, 1000000000u,
    };
    unsigned int digits = 1u;

    while ((digits <= (sizeof(limits) / sizeof(limits[0]))) &&
           (value >= limits[digits - 1u])) {
        ++digits;
    }
    return digits;
}

static int write_padding(unsigned int count, char padding)
{
    int written = 0;

    while (count > 0u) {
        written += write_character(padding);
        --count;
    }
    return written;
}

static int write_unsigned_decimal(uint32_t value, unsigned int width,
                                  char padding)
{
    static const uint32_t places[] = {
        1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
        10000u, 1000u, 100u, 10u, 1u,
    };
    const unsigned int digits = decimal_digits(value);
    bool started = false;
    int written = 0;
    size_t index;

    if (width > digits) {
        written += write_padding(width - digits, padding);
    }
    for (index = 0u; index < (sizeof(places) / sizeof(places[0])); ++index) {
        uint8_t digit = 0u;

        while (value >= places[index]) {
            value -= places[index];
            ++digit;
        }
        if ((digit != 0u) || started || (places[index] == 1u)) {
            written += write_character((char)('0' + digit));
            started = true;
        }
    }
    return written;
}

static unsigned int hexadecimal_digits(uint32_t value)
{
    unsigned int digits = 1u;

    while ((digits < 8u) && ((value >> (digits * 4u)) != 0u)) {
        ++digits;
    }
    return digits;
}

static int write_unsigned_hexadecimal(uint32_t value, unsigned int width,
                                      char padding, bool uppercase)
{
    const char *const alphabet = uppercase ? "0123456789ABCDEF" :
                                             "0123456789abcdef";
    const unsigned int digits = hexadecimal_digits(value);
    int written = 0;
    unsigned int position;

    if (width > digits) {
        written += write_padding(width - digits, padding);
    }
    for (position = digits; position > 0u; --position) {
        const unsigned int shift = (position - 1u) * 4u;
        written += write_character(alphabet[(value >> shift) & 0x0Fu]);
    }
    return written;
}

static int write_string(const char *text, unsigned int width)
{
    const char *cursor = (text != NULL) ? text : "(null)";
    unsigned int length = 0u;
    int written = 0;

    while (cursor[length] != '\0') {
        ++length;
    }
    if (width > length) {
        written += write_padding(width - length, ' ');
    }
    written += _write(1, (char *)cursor, (int)length);
    return written;
}

static int format_output(const char *format, va_list arguments)
{
    int written = 0;

    while (*format != '\0') {
        unsigned int width = 0u;
        char padding = ' ';
        bool long_argument = false;
        bool size_argument = false;
        char conversion;

        if (*format != '%') {
            written += write_character(*format);
            ++format;
            continue;
        }
        ++format;
        if (*format == '%') {
            written += write_character('%');
            ++format;
            continue;
        }
        if (*format == '0') {
            padding = '0';
            ++format;
        }
        while ((*format >= '0') && (*format <= '9')) {
            width = (width * 10u) + (unsigned int)(*format - '0');
            ++format;
        }
        if (*format == 'l') {
            long_argument = true;
            ++format;
        } else if (*format == 'z') {
            size_argument = true;
            ++format;
        }
        conversion = *format;
        if (conversion == '\0') {
            break;
        }
        ++format;

        switch (conversion) {
        case 'c':
            written += write_character((char)va_arg(arguments, int));
            break;
        case 's':
            written += write_string(va_arg(arguments, const char *), width);
            break;
        case 'd':
        case 'i': {
            const int32_t signed_value = long_argument ?
                (int32_t)va_arg(arguments, long) :
                (int32_t)va_arg(arguments, int);
            uint32_t magnitude = (uint32_t)signed_value;

            if (signed_value < 0) {
                written += write_character('-');
                magnitude = 0u - magnitude;
                if (width > 0u) {
                    --width;
                }
            }
            written += write_unsigned_decimal(magnitude, width, padding);
            break;
        }
        case 'u': {
            uint32_t value;

            if (long_argument) {
                value = (uint32_t)va_arg(arguments, unsigned long);
            } else if (size_argument) {
                value = (uint32_t)va_arg(arguments, size_t);
            } else {
                value = (uint32_t)va_arg(arguments, unsigned int);
            }
            written += write_unsigned_decimal(value, width, padding);
            break;
        }
        case 'x':
        case 'X': {
            uint32_t value;

            if (long_argument) {
                value = (uint32_t)va_arg(arguments, unsigned long);
            } else if (size_argument) {
                value = (uint32_t)va_arg(arguments, size_t);
            } else {
                value = (uint32_t)va_arg(arguments, unsigned int);
            }
            written += write_unsigned_hexadecimal(value, width, padding,
                                                   conversion == 'X');
            break;
        }
        case 'p':
            written += write_string("0x", 0u);
            written += write_unsigned_hexadecimal(
                (uint32_t)(uintptr_t)va_arg(arguments, void *), 8u, '0', false);
            break;
        default:
            written += write_character('%');
            written += write_character(conversion);
            break;
        }
    }
    return written;
}

int _write(int file, char *data, int length)
{
    (void)file;
    if ((data == NULL) || (length <= 0)) {
        return 0;
    }
    debug_uart_write_bytes((const uint8_t *)data, (size_t)length);
    return length;
}

int printf(const char *format, ...)
{
    int written;
    va_list arguments;

    va_start(arguments, format);
    written = format_output(format, arguments);
    va_end(arguments);
    return written;
}

int log_printf(const char *format, ...)
{
    int written;
    va_list arguments;

    va_start(arguments, format);
    written = format_output(format, arguments);
    va_end(arguments);
    return written;
}

void log_vprintf(const char *format, va_list arguments)
{
    (void)format_output(format, arguments);
}

void log_message(const char *tag, const char *format, ...)
{
    va_list arguments;

    (void)log_printf("[%s] ", tag);
    va_start(arguments, format);
    log_vprintf(format, arguments);
    va_end(arguments);
    (void)log_printf("\r\n");
}
