#include <stdint.h>
#include <stddef.h>
typedef struct { struct { uint32_t BaudRatePrescaler; } Init; } SPI_HandleTypeDef;
#define SPI_BAUDRATEPRESCALER_4 4
#define SPI_BAUDRATEPRESCALER_128 128
#define __HAL_SPI_ENABLE(h) ((void)(h))
#define __HAL_SPI_DISABLE(h) ((void)(h))
#define SD_CS_GPIO_Port 0
#define SD_CS_Pin 0
#define GPIO_PIN_RESET 0
#define GPIO_PIN_SET 1
void HAL_GPIO_WritePin(int port,int pin,int v);
int HAL_SPI_Init(SPI_HandleTypeDef*h);
int HAL_SPI_TransmitReceive(SPI_HandleTypeDef*h,uint8_t*tx,uint8_t*rx,uint16_t n,uint32_t t);
int HAL_SPI_Transmit(SPI_HandleTypeDef*h,uint8_t*tx,uint16_t n,uint32_t t);
uint32_t HAL_GetTick(void); void HAL_Delay(uint32_t);
