// myboard.h

// setting first overrides the value in the default header

// flash is read only during start-up, at 125 MHz: 62.5 MHz for the flash, the same as 250 MHz with a divider of 4
#define PICO_FLASH_SPI_CLKDIV 2
//#define PICO_FLASH_SPI_CLKDIV 4     // use for slower flash (e.g. zbit)

// pick up the rest of the settings
#include "boards/pico.h"
