#ifndef UC1701_CONFIG_H
#define UC1701_CONFIG_H

/* Board wiring. Pin numbers refer to GPIOB. */
#define UC1701_CS_PIN                 0u
#define UC1701_DC_PIN                 1u
#define UC1701_RESET_PIN              10u

/* Panel-specific settings; adjust these if the image is shifted or mirrored. */
#define UC1701_COLUMN_OFFSET          0u
#define UC1701_SEG_DIRECTION_COMMAND  0xA0u
#define UC1701_COM_DIRECTION_COMMAND  0xC8u
#define UC1701_RESISTOR_RATIO_COMMAND 0x23u
#define UC1701_DEFAULT_CONTRAST       0x27u

#endif
