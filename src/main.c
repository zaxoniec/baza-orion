/* ORION BASE: first-person game engine for a 64K Atari XL/XE with an A8PicoCart (purple RP2040 Pico clone).
   Core 0: cartridge bus.  Core 1: the game (game.c).
   Bus handling and pin assignment follow A8PicoCart by Robin Edwards. */
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/bootrom.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"
#include "hardware/sync.h"
#include "game.h"

#define ALL_GPIO_MASK  0x3FFFFFFF
#define ADDR_GPIO_MASK 0x00001FFF
#define DATA_GPIO_MASK 0x001FE000
#define CCTL_GPIO_MASK 0x00200000
#define PHI2_GPIO_MASK 0x00400000
#define RW_GPIO_MASK   0x00800000
#define S4_GPIO_MASK   0x01000000
#define S5_GPIO_MASK   0x02000000
#define PHI2_PIN 22
#define RD4_PIN  26
#define RD5_PIN  27

extern const uint8_t numen_boot[];
static volatile uint32_t vbl;               /* counted by core 0 */
static volatile uint8_t keys=0;
static uint8_t win[2][WIN_SIZE] __attribute__((aligned(4)));
static const uint8_t *volatile front;      /* window the Atari sees */
static const uint8_t *volatile ready;      /* finished window waiting for the vertical blank */

static void __no_inline_not_in_flash_func(core1_loop)(void){
  int back=1, n=0, fps=50; uint32_t t0=vbl;
  for(;;){
    uint32_t v=vbl;
    uint32_t us=time_us_32();
    game_frame(win[back],v,keys,fps);
    game_us=time_us_32()-us;
    __dmb();
    ready=win[back]; n++;
    if(v-t0>=50){ fps=(n*50+25)/(v-t0); if(fps>50) fps=50; n=0; t0=v; }
    while(ready) tight_loop_contents();    /* taken by core 0 at the Atari's vertical blank */
    back^=1;
  }
}
static void core1_main(void){ game_mhz=(frequency_count_khz(CLOCKS_FC0_SRC_VALUE_CLK_SYS)+500)/1000; core1_loop(); }

/* Everything the loop needs stays in registers; the address (A0-A12) is offset by S5 -> +$2000. */
static void __noinline __scratch_y("bus") bus_loop(void){      /* own memory bank: never waits for core 1 */
  const uint8_t *f=front; uint32_t pins, gap=30000;   /* gap: bus cycles since the last vertical blank */
  sio_hw_t *const sio=sio_hw;
  const uint32_t phi=PHI2_GPIO_MASK, data=DATA_GPIO_MASK;
  for(;;){
    while(!((pins=sio->gpio_in)&phi)) ;
    if(pins&RW_GPIO_MASK){
      if((pins&(S4_GPIO_MASK|S5_GPIO_MASK))!=(S4_GPIO_MASK|S5_GPIO_MASK)){
        const uint8_t *p=f; if(pins&S4_GPIO_MASK) p+=0x2000;
        uint32_t d=(uint32_t)p[(pins<<19)>>19]<<13;
        sio->gpio_clr=data; sio->gpio_set=d; sio->gpio_oe_set=data;
        gap++;
        while(sio->gpio_in&phi) ;
        sio->gpio_oe_clr=data;
        continue;
      }
    } else if(!(pins&CCTL_GPIO_MASK)&&gap>25000){  /* write to $D5xx: vertical blank, swap windows.
                                              A noisy PHI2 can show one write several times: count it once.
                                              (a PAL frame is 35568 cycles) */
      gap=0;
      keys=pins; vbl=vbl+1;                 /* the keys arrive as the low address byte */
      const uint8_t *r=ready;
      if(r){ f=r; ready=0; }
    }
    gap++;
    while(sio->gpio_in&phi) ;
  }
}

int main(void){
  gpio_init(PHI2_PIN); gpio_set_dir(PHI2_PIN,GPIO_IN);
  while(!gpio_get(PHI2_PIN))
    if(to_ms_since_boot(get_absolute_time())>1500) reset_usb_boot(0,0);  /* no Atari: plugged into a PC */

  gpio_init_mask(ALL_GPIO_MASK);
  gpio_set_dir_in_masked(ADDR_GPIO_MASK|DATA_GPIO_MASK|CCTL_GPIO_MASK|PHI2_GPIO_MASK|RW_GPIO_MASK|S4_GPIO_MASK|S5_GPIO_MASK);
  gpio_put(RD4_PIN,1); gpio_put(RD5_PIN,1); gpio_set_dir(RD4_PIN,GPIO_OUT); gpio_set_dir(RD5_PIN,GPIO_OUT);

  game_window_init(win[0]); game_window_init(win[1]);
  memcpy(win[0]+0x3F00,numen_boot,256); memcpy(win[1]+0x3F00,numen_boot,256);
  win[0][0x100]=0x4C; win[0][0x101]=0x00; win[0][0x102]=0x06;               /* JMP $0600: nothing to show yet */
  front=win[0];

  vreg_set_voltage(VREG_VOLTAGE_1_20); busy_wait_us(200);
  set_sys_clock_khz(250000,true);
  multicore_launch_core1(core1_main);
  save_and_disable_interrupts();
  bus_loop();
}
