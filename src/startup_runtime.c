
extern unsigned int __bss_start__;
extern unsigned int __bss_end__;

int main(void);

void Reset_C_Handler(void)
{
    volatile unsigned int *p = &__bss_start__;

    while (p < &__bss_end__)
    {
        *p++ = 0;
    }

    (void)main();

    while (1)
    {
        __asm volatile ("nop");
    }
}
