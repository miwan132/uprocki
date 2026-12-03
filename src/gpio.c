#include "MKL05Z4.h"
#include "gpio.h"

#define LED_RED_PIN  8u
#define LED_RED_MASK (1u << LED_RED_PIN)

void GPIO_Init(void)
{
    // Włączenie zegara portu B
    SIM->SCGC5 |= SIM_SCGC5_PORTB_MASK;

    // Wybór funkcji GPIO dla PTB8
    PORTB->PCR[LED_RED_PIN] = PORT_PCR_MUX(1);

    // Stan wysoki: LED zgaszona
    GPIOB->PSOR = LED_RED_MASK;

    // Konfiguracja jako wyjście
    GPIOB->PDDR |= LED_RED_MASK;
}

void GPIO_LED_On(void)
{
    GPIOB->PCOR = LED_RED_MASK;
}

void GPIO_LED_Off(void)
{
    GPIOB->PSOR = LED_RED_MASK;
}

void GPIO_LED_Toggle(void)
{
    GPIOB->PTOR = LED_RED_MASK;
}