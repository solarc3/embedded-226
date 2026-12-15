// Moogerfaker. Incluido desde USER CODE 0 de main.c.
#pragma once
#include <math.h>
#include <string.h>

// PLLI2S 96 MHz / (256 * 8). Revisar si cambia el reloj en CubeMX.
#define MF_FS 46875.0f
#define MF_MASK 4095u
#define MF_ADDRESS (0x3Cu << 1)
#define MF_OFFSET 0u // SSD1306. Para SH1106 probar 2.
static volatile int16_t mf_trace[MF_MASK+1];
static volatile uint32_t mf_head;
static volatile float mf_hz=220, mf_gain, mf_cut=.4f, mf_res;
static volatile unsigned mf_wave;
static float mf_sine[257];
static uint8_t mf_pixels[8][128];
static volatile uint32_t mf_frames, mf_errors;

static void mf_prepare(void) {
  for(int i=0;i<=256;i++) mf_sine[i]=sinf(6.28318530718f*i/256);
}

// Corre en las interrupciones de I2S. Sin I2C, asignaciones ni esperas.
static void mf_render(int16_t *dst) {
  static float phase, level, a, b, c, d;
  float step=mf_hz/MF_FS, goal=mf_gain, g=mf_cut, k=mf_res;
  unsigned wave=mf_wave;
  uint32_t head=mf_head;
  for(unsigned i=0;i<AUDIO_BLOCK;i++) {
    float x;
    if(wave==0) {
      float p=phase*256;
      int j=(int)p;
      x=mf_sine[j]+(p-j)*(mf_sine[j+1]-mf_sine[j]);
    } else if(wave==1) x=1-4*fabsf(phase-.5f);
    else {
      // PolyBLEP en los dos flancos de la onda cuadrada.
      x=phase<.5f ? 1.f : -1.f;
      float t;
      if(phase<step) {t=1-phase/step; x-=t*t;}
      else if(phase>1-step) {t=1-(1-phase)/step; x+=t*t;}
      else if(fabsf(phase-.5f)<step) {
        t=1-fabsf(phase-.5f)/step; x+=phase<.5f ? -t*t : t*t;
      }
    }
    phase+=step;
    if(phase>=1) phase-=1;
    float u=x-k*d;
    u/=1+fabsf(u);
    a+=g*(u-a); b+=g*(a-b); c+=g*(b-c); d+=g*(c-d);
    level+=.002f*(goal-level);
    int16_t sample=(int16_t)(d*(1+.35f*k)*level*6000);
    dst[2*i]=dst[2*i+1]=sample;
    mf_trace[head++ & MF_MASK]=sample;
  }
  mf_head=head;
}

// TIM3 en cuadratura: ajustar a 2 si el encoder da dos cuentas por muesca.
#define MF_COUNTS_PER_STEP 4
static void mf_controls(void) {
  uint16_t previous=(uint16_t)__HAL_TIM_GET_COUNTER(&htim3);
  int pending=0;
  unsigned stable=0, pressed=0;
  float offset=0;
  const float span=12.f*log2f(40.f);
  float f[4];
  for(int i=0;i<4;i++) f[i]=pots[i];
  for(;;) {
    for(int i=0;i<4;i++) f[i]+=.24f*(pots[i]-f[i]);
    // Diferencia modular, también al pasar de 0 a 65535 y viceversa.
    uint16_t now=(uint16_t)__HAL_TIM_GET_COUNTER(&htim3);
    pending+=(int16_t)(now-previous);
    previous=now;
    int steps=pending/MF_COUNTS_PER_STEP;
    pending-=steps*MF_COUNTS_PER_STEP;

    // El pot mueve la base, el encoder transpone sin acumular pasos fuera de rango.
    float base=span*f[0]/4095.f;
    offset+=steps;
    if(offset < -base) offset=-base;
    if(offset > span-base) offset=span-base;
    mf_hz=40.f*exp2f((base+offset)/12.f);
    float fc=80*powf(125,f[1]/4095);
    mf_cut=1-expf(-6.28318530718f*fc/MF_FS);
    mf_res=3.6f*f[2]/4095;
    mf_gain=f[3]<20 ? 0 : f[3]/4095;
    // PB7 activo en bajo. Cuatro lecturas consecutivas por transición.
    unsigned down=HAL_GPIO_ReadPin(ENC_SW_GPIO_Port,ENC_SW_Pin)==GPIO_PIN_RESET;
    if(down==pressed) stable=0;
    else if(++stable>=4) {
      stable=0;
      pressed=down;
      if(pressed) mf_wave=(mf_wave+1)%3;
    }
    osDelay(5);
  }
}

static void mf_dot(unsigned x,unsigned y) {
  mf_pixels[y>>3][x]|=(uint8_t)(1u<<(y&7));
}
static void mf_draw(void) {
  memset(mf_pixels,0,sizeof mf_pixels);
  for(unsigned y=8;y<64;y+=8)
    for(unsigned x=0;x<128;x+=y==32 ? 4 : 16) mf_dot(x,y);
  for(unsigned y=0;y<64;y+=4) mf_dot(64,y);
  // Base de tiempo escalonada. Disparo ascendente en el audio posfiltro.
  float hz=mf_hz;
  unsigned stride=hz<100 ? 12 : hz<350 ? 5 : hz<850 ? 2 : 1;
  uint32_t start=mf_head-128*stride;
  for(unsigned n=0;n<1200;n++) {
    uint32_t p=start-n;
    if(mf_trace[(p-1)&MF_MASK]<=0 && mf_trace[p&MF_MASK]>0) {start=p;break;}
  }
  int last=32;
  for(unsigned x=0;x<128;x++) {
    int y=32-mf_trace[(start+x*stride)&MF_MASK]/122;
    if(y<0) y=0;
    if(y>63) y=63;
    if(!x) last=y;
    while(last!=y) {mf_dot(x,last);last+=last<y ? 1 : -1;}
    mf_dot(x,y);
  }
}

static int mf_write(uint8_t control,uint8_t *data,unsigned n) {
  return HAL_I2C_Mem_Write(&hi2c3,MF_ADDRESS,control,I2C_MEMADD_SIZE_8BIT,
                           data,n,20)==HAL_OK;
}
static int mf_send(void) {
  for(unsigned page=0;page<8;page++) {
    uint8_t addr[]={0xB0|page,MF_OFFSET,0x10};
    if(!mf_write(0,addr,sizeof addr) || !mf_write(0x40,mf_pixels[page],128)) return 0;
  }
  return 1;
}
static void mf_display(void *arg) {
  (void)arg;
  uint8_t init[]={0xAE,0xD5,0x80,0xA8,63,0xD3,0,0x40,0x8D,0x14,
                  0x20,2,0xA1,0xC8,0xDA,0x12,0x81,0x88,0xD9,0xF1,
                  0xDB,0x40,0xA4,0xA6,0x2E};
  uint8_t on=0xAF;
  osDelay(120);
  for(;;) {
    if(mf_write(0,init,sizeof init)) {
      mf_draw();
      if(mf_send() && mf_write(0,&on,1)) {
        for(;;) {
          uint32_t tick=osKernelGetTickCount();
          mf_draw();
          if(!mf_send()) break;
          mf_frames++;
          uint32_t used=osKernelGetTickCount()-tick;
          osDelay(used<34 ? 34-used : 1);
        }
      }
    }
    mf_errors++;
    osDelay(500);
  }
}
static const osThreadAttr_t mf_attr={
  .name="scope", .stack_size=2048, .priority=osPriorityLow
};
