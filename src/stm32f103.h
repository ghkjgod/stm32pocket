#ifndef STM32F103_H
#define STM32F103_H

#include <stdint.h>

typedef struct {
    volatile uint32_t CR;
    volatile uint32_t CFGR;
    volatile uint32_t CIR;
    volatile uint32_t APB2RSTR;
    volatile uint32_t APB1RSTR;
    volatile uint32_t AHBENR;
    volatile uint32_t APB2ENR;
    volatile uint32_t APB1ENR;
} rcc_type;

typedef struct {
    volatile uint32_t CRL;
    volatile uint32_t CRH;
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t BRR;
    volatile uint32_t LCKR;
} gpio_type;

typedef struct {
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t SR;
    volatile uint32_t DR;
    volatile uint32_t CRCPR;
    volatile uint32_t RXCRCR;
    volatile uint32_t TXCRCR;
    volatile uint32_t I2SCFGR;
    volatile uint32_t I2SPR;
} spi_type;

typedef struct {
    volatile uint32_t SR;
    volatile uint32_t DR;
    volatile uint32_t BRR;
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t CR3;
    volatile uint32_t GTPR;
} usart_type;

typedef struct {
    volatile uint32_t SR;
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t SMPR1;
    volatile uint32_t SMPR2;
    volatile uint32_t JOFR1;
    volatile uint32_t JOFR2;
    volatile uint32_t JOFR3;
    volatile uint32_t JOFR4;
    volatile uint32_t HTR;
    volatile uint32_t LTR;
    volatile uint32_t SQR1;
    volatile uint32_t SQR2;
    volatile uint32_t SQR3;
    volatile uint32_t JSQR;
    volatile uint32_t JDR1;
    volatile uint32_t JDR2;
    volatile uint32_t JDR3;
    volatile uint32_t JDR4;
    volatile uint32_t DR;
} adc_type;

typedef struct {
    volatile uint32_t ISR;
    volatile uint32_t IFCR;
} dma_type;

typedef struct {
    volatile uint32_t CCR;
    volatile uint32_t CNDTR;
    volatile uint32_t CPAR;
    volatile uint32_t CMAR;
    volatile uint32_t RESERVED;
} dma_channel_type;

typedef struct {
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t SMCR;
    volatile uint32_t DIER;
    volatile uint32_t SR;
    volatile uint32_t EGR;
    volatile uint32_t CCMR1;
    volatile uint32_t CCMR2;
    volatile uint32_t CCER;
    volatile uint32_t CNT;
    volatile uint32_t PSC;
    volatile uint32_t ARR;
    volatile uint32_t RCR;
    volatile uint32_t CCR1;
    volatile uint32_t CCR2;
    volatile uint32_t CCR3;
    volatile uint32_t CCR4;
    volatile uint32_t BDTR;
    volatile uint32_t DCR;
    volatile uint32_t DMAR;
} tim_type;

#define RCC                 ((rcc_type *)0x40021000u)
#define GPIOA               ((gpio_type *)0x40010800u)
#define GPIOB               ((gpio_type *)0x40010C00u)
#define GPIOC               ((gpio_type *)0x40011000u)
#define SPI1                ((spi_type *)0x40013000u)
#define USART1              ((usart_type *)0x40013800u)
#define USART2              ((usart_type *)0x40004400u)
#define ADC1                ((adc_type *)0x40012400u)
#define DMA1                ((dma_type *)0x40020000u)
#define DMA1_CHANNEL1       ((dma_channel_type *)0x40020008u)
#define DMA1_CHANNEL7       ((dma_channel_type *)0x40020080u)
#define TIM2                ((tim_type *)0x40000000u)
#define TIM3                ((tim_type *)0x40000400u)
#define TIM4                ((tim_type *)0x40000800u)
#define FLASH_ACR           (*(volatile uint32_t *)0x40022000u)

#define SYST_CSR            (*(volatile uint32_t *)0xE000E010u)
#define SYST_RVR            (*(volatile uint32_t *)0xE000E014u)
#define SYST_CVR            (*(volatile uint32_t *)0xE000E018u)
#define NVIC_ISER1          (*(volatile uint32_t *)0xE000E104u)
#define NVIC_ISER0          (*(volatile uint32_t *)0xE000E100u)
#define NVIC_ICER1          (*(volatile uint32_t *)0xE000E184u)
#define NVIC_ICER0          (*(volatile uint32_t *)0xE000E180u)
#define NVIC_ICPR1          (*(volatile uint32_t *)0xE000E284u)
#define NVIC_ICPR0          (*(volatile uint32_t *)0xE000E280u)

#define RCC_APB2ENR_AFIOEN  (1u << 0)
#define RCC_APB2ENR_IOPAEN  (1u << 2)
#define RCC_APB2ENR_IOPBEN  (1u << 3)
#define RCC_APB2ENR_IOPCEN  (1u << 4)
#define RCC_APB2ENR_SPI1EN  (1u << 12)
#define RCC_APB2ENR_ADC1EN  (1u << 9)
#define RCC_APB2ENR_USART1EN (1u << 14)
#define RCC_APB1ENR_USART2EN (1u << 17)
#define RCC_APB1ENR_TIM2EN   (1u << 0)
#define RCC_APB1ENR_TIM3EN   (1u << 1)
#define RCC_APB1ENR_TIM4EN   (1u << 2)
#define RCC_AHBENR_DMA1EN    (1u << 0)

#define GPIO_PIN_SET(pin)   (1u << (pin))
#define GPIO_PIN_RESET(pin) (1u << ((pin) + 16u))

#endif
