/* SD kartın SPI modundaki byte düzeyinde taklidi: CMD59 açılmadıkça CRC alanına ANLAMSIZ değer koyar */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "main.h"
#include "sd_kart.h"
SPI_HandleTypeDef hspi2;
#define NB 64
static uint8_t mem[NB][512], q[600], kom[6], vb[514]; static int qh,qt,kn,cs=1,crc_on,idle,vsay=-1,hazir_say; static uint32_t vbl,tik; static long gec,red;
static int boz; /* 1/boz olasılıkla bir bit bozulur; 0: yok */
static uint32_t rng=9; static uint32_t r(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static uint16_t c16(const uint8_t*p,int n){uint16_t c=0;while(n--){c^=(uint16_t)(*p++<<8);for(int i=0;i<8;i++)c=(uint16_t)(c&0x8000?(c<<1)^0x1021:c<<1);}return c;}
static uint8_t c7(const uint8_t*p,int n){unsigned c=0;while(n--){c^=*p++;for(int i=0;i<8;i++)c=c&0x80?(c<<1)^0x12:c<<1;c&=0xFF;}return (uint8_t)(c|1);}
static void put(uint8_t b){q[qt++]=b;}
static void veri(const uint8_t*d,int n){put(0xFF);put(0xFE);for(int i=0;i<n;i++)put(d[i]);uint16_t c=crc_on?c16(d,n):(uint16_t)r();put(c>>8);put((uint8_t)c);}
static void komut(void){int c=kom[0]&0x3F;uint32_t a=(uint32_t)kom[1]<<24|kom[2]<<16|kom[3]<<8|kom[4];qh=qt=0;put(0xFF);
 if((crc_on||c==0||c==8)&&c7(kom,5)!=kom[5]){put((uint8_t)(0x08|idle));red++;return;}
 switch(c){case 0:idle=1;crc_on=0;hazir_say=3;put(1);break;case 8:put(1);put(0);put(0);put(1);put(0xAA);break;
 case 59:crc_on=a&1;put((uint8_t)idle);break;case 55:put((uint8_t)idle);break;case 41:if(--hazir_say<=0)idle=0;put((uint8_t)idle);break;
 case 58:put(0);put(0xC0);put(0xFF);put(0x80);put(0);break;case 9:{uint8_t d[16]={0x40};d[9]=9;put(0);veri(d,16);}break;
 case 17:put(a<NB?0:0x40);if(a<NB)veri(mem[a],512);break;case 24:put(0);vbl=a;vsay=-2;break;default:put(4);}}
static uint8_t deg(uint8_t g){tik++;if(cs)return 0xFF;uint8_t o=qh<qt?q[qh++]:0xFF;
 if(boz&&r()%boz==0){o^=(uint8_t)(1<<(r()%8));} if(boz&&r()%boz==0)g^=(uint8_t)(1<<(r()%8));
 if(vsay==-2){if(g==0xFE&&qh>=qt)vsay=0;return o;}
 if(vsay>=0){vb[vsay++]=g;if(vsay==514){vsay=-1;qh=qt=0;int ok=!crc_on||c16(vb,512)==(uint16_t)(vb[512]<<8|vb[513]);if(ok&&vbl<NB){memcpy(mem[vbl],vb,512);gec++;put(0xE5);put(0);put(0);}else{red++;put(0xEB);}}return o;}
 if(kn||((g&0xC0)==0x40)){kom[kn++]=g;if(kn==6){kn=0;komut();}}return o;}
void HAL_GPIO_WritePin(int p,int n,int v){(void)p;(void)n;cs=v;if(v){kn=0;vsay=-1;qh=qt=0;}}
int HAL_SPI_Init(SPI_HandleTypeDef*h){(void)h;return 0;}
int HAL_SPI_TransmitReceive(SPI_HandleTypeDef*h,uint8_t*t,uint8_t*x,uint16_t n,uint32_t z){(void)h;(void)z;for(int i=0;i<n;i++)x[i]=deg(t[i]);return 0;}
int HAL_SPI_Transmit(SPI_HandleTypeDef*h,uint8_t*t,uint16_t n,uint32_t z){(void)h;(void)z;for(int i=0;i<n;i++)deg(t[i]);return 0;}
uint32_t HAL_GetTick(void){return tik/64;} void HAL_Delay(uint32_t m){tik+=m*64;}
int main(void){uint8_t a[512],b[512];int rc=sd_baslat();printf("baslat %d, blok sayisi %lu\n",rc,(unsigned long)sd_blok_sayisi());
 int w=0,o=0,es=0;for(int i=0;i<200;i++){for(int j=0;j<512;j++)a[j]=(uint8_t)r();w+=sd_blok_yaz(i%NB,a)==0;int q2=sd_blok_oku(i%NB,b)==0;o+=q2;es+=q2&&!memcmp(a,b,512);}
 printf("temiz hat: yazma %d/200, okuma %d/200, dogru %d\n",w,o,es);
 boz=4000;int sessiz=0,yh=0,oh=0;for(int i=0;i<5000;i++){for(int j=0;j<512;j++)a[j]=(uint8_t)r();if(sd_blok_yaz(i%NB,a)!=0){yh++;continue;}if(memcmp(mem[i%NB],a,512))sessiz++;if(sd_blok_oku(i%NB,b)!=0)oh++;else if(memcmp(mem[i%NB],b,512))sessiz++;}
 printf("gurultulu hat (5000 yaz+oku): kart %ld paketi reddetti, bildirilen hata yaz %d oku %d, SESSIZ BOZULMA %d\n",red,yh,oh,sessiz);return 0;}
