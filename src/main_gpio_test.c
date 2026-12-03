#include <stdint.h>
#include "gpio.h"

int main(void)
{
    GPIO_Init();

    while (1)
    {
        GPIO_LED_On();

        for (volatile uint32_t i = 0; i < 20000000u; i++)
        {
            __asm volatile ("nop");
        }

        GPIO_LED_Off();

        for (volatile uint32_t i = 0; i < 20000000u; i++)
        {
            __asm volatile ("nop");
        }
    }
}