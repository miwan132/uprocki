#include "main.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "font8x8.h"

#define width_bytes 81
#define height 400
uint8_t framebuffer[height][width_bytes];
uint8_t row_bg[400] = {0};// tablica zamiast pętli w przerwaniu bo powoduje to nierówne rysowanie stref

void Clock_Init_64MHz(void) {
	FLASH->ACR &= ~(FLASH_ACR_LATENCY);
	FLASH->ACR |=(2 << FLASH_ACR_LATENCY_Pos) | FLASH_ACR_PRFTEN;
	RCC->PLLCFGR = RCC_PLLCFGR_PLLSRC_HSI | (1U << RCC_PLLCFGR_PLLM_Pos) | (25U << RCC_PLLCFGR_PLLN_Pos) | (3U << RCC_PLLCFGR_PLLR_Pos) | RCC_PLLCFGR_PLLREN;
	RCC->CR |= RCC_CR_PLLON;
	while(!(RCC->CR & RCC_CR_PLLRDY)) {}
	RCC->CFGR = RCC_CFGR_SW_1;
	while((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_1) {}
}

void VGA_Sync_Init(void) {
	RCC->IOPENR |= RCC_IOPENR_GPIOAEN;
	RCC->APBENR1 |= RCC_APBENR1_TIM3EN;
	RCC->APBENR2 |= RCC_APBENR2_TIM1EN;

	GPIOA->MODER &= ~((3U << 12) | (3U << 16));
	GPIOA->MODER |= (2U << 12) | (2U << 16);
	GPIOA->OSPEEDR |= (3U << 12) | (3U << 16);
	GPIOA->AFR[0] |= (1U << 24);
	GPIOA->AFR[1] |= (2U << 0);

	//KONFIGURACJA RGB
	GPIOA->MODER &= ~((3U << 0) | (3U << 2));
	GPIOA->MODER |= (1U << 0) | (1U << 2);
	GPIOA->OSPEEDR |= (3U << 0) | (3U << 2);

	//USTAWIANIE TIM1 I TIM3
	TIM1->PSC =0;
	TIM1->ARR = 1588;//DO KIEDY LICZY LICZNIK, USTALA CZESTOTLIWOSC
	TIM1->CCR1 = 191;//DO ILU TRWA STAN NISKI
	TIM1->CCMR1 = (6U << 4) | (1U << 3); //TRYB PWM, BUFOROWANIE
	TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC1P; // WŁĄCZA WYJŚCIE KANAŁU I ODWRACA POLARYZACJĘ
	TIM1->CR2 = (2U << TIM_CR2_MMS_Pos);//WYBOR MASTERA
	TIM1->BDTR = TIM_BDTR_MOE;//WŁĄCZA TIMER
	TIM1->EGR = TIM_EGR_UG;//WPISUJE WARTOSCI DO REJESTRU PRZED STARTEM

	TIM3->PSC =0;
	TIM3->ARR = 524;
	TIM3->CCR1 = 2;
	TIM3->CCMR1 = (6U << 4) | (1U << 3);
	TIM3->CCER |= TIM_CCER_CC1E | TIM_CCER_CC1P;
	TIM3->SMCR |= (7U << TIM_SMCR_SMS_Pos) | (0U << TIM_SMCR_TS_Pos);//ZEWNETRZNY ZEGAR I PODLACZA TIM1
	TIM3->EGR = TIM_EGR_UG;

	TIM3->CR1 |= TIM_CR1_CEN; // NAJPIERW WLACZA SLAVE POTEM MASTER ZEBY JUZ NASLUCHIWAL
	TIM1->CR1 |= TIM_CR1_CEN;
}

void VGA_SPI_Init(void) {
	RCC->IOPENR |= RCC_IOPENR_GPIOAEN;
	RCC->APBENR2 |= RCC_APBENR2_SPI1EN;
	GPIOA->MODER &= ~(3U << 14);
	GPIOA->MODER |= (2U << 14);
	GPIOA->OSPEEDR |= (3U << 14);
	GPIOA->AFR[0] &= ~(15U << 28);
	SPI1->CR1 |= SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI;//USTAWIAM SPI NA MASTER, 16MHZ WYSYŁANIA DANYCH I PODŁĄCZAM NSS NA STAŁE DO 1 ŻEBY NIE WYŁĄCZYŁO SPI
	SPI1->CR2 |= SPI_CR2_TXDMAEN | (7U << SPI_CR2_DS_Pos); // WŁĄCZENIE DMA I USTAWIENIE NA 8 BITÓW SPI
	SPI1->CR1 |= SPI_CR1_SPE;
}

void VGA_DMA_Init(void) {
	RCC->AHBENR |= RCC_AHBENR_DMA1EN;
	DMAMUX1_Channel0->CCR = 17U;//PODLOCZONY SYGNAL Z NADAJNIKA SPI
	DMA1_Channel1->CPAR = (uint32_t)&(SPI1->DR);//DOKĄD WRZUCANE BĘDĄ DANE & WSKAZUJE ASDRES W PAMIĘCI
	DMA1_Channel1->CCR = DMA_CCR_DIR | DMA_CCR_MINC | DMA_CCR_PL; // KIERUNEK WYSYŁANIA DANYCH, AUTOMATYCZNA INKREMENTACJA I NAJWYZSZY PRIORYTET
	TIM1->CCR2 = 145;// WCZESNIEJSZE PRZERWANIE NA DMA 11 TAKTOW PRZED KRAWĘDZIĄ LEWEGO OBRAZU, przy źle ustawionym, 155 bylo przed niebieskim tlem
	TIM1->DIER |= TIM_DIER_CC2IE;//WŁĄCZA PRZERWANIE GDY CCR2=385
	NVIC_EnableIRQ(TIM1_CC_IRQn);

	DMA1_Channel1->CCR |= DMA_CCR_TCIE; // zakonczenie transferu
	NVIC_EnableIRQ(DMA1_Channel1_IRQn);
}

void TIM1_CC_IRQHandler(void) {
	TIM1->SR = ~TIM_SR_CC2IF;//KASOWANIE PRZERWANIA
	uint32_t line = TIM3->CNT;//odczyt pionowej linii
	if(line >= 75 && line < 475) {
		uint32_t row = (line-75);
		DMA1_Channel1->CCR &= ~(DMA_CCR_EN);
		DMA1->IFCR = DMA_IFCR_CGIF1;
		DMA1_Channel1->CMAR = (uint32_t)&framebuffer[row];
		DMA1_Channel1->CNDTR = width_bytes;
		DMA1_Channel1->CCR |= DMA_CCR_EN; // to przeniesione z dolu ifa bo procesor sprawdzal dwa warunki i przez to ramka sie przesuwala

		GPIOA->BSRR = row_bg[row];
	}
}

void DMA1_Channel1_IRQHandler(void) {
	DMA1->IFCR = DMA_IFCR_CTCIF1;
	GPIOA->BSRR = GPIO_BSRR_BR0 | GPIO_BSRR_BR1;

}

void Clear_Screen(void) {
	for(int x=0; x<height; x++){
		for(int y=0; y<width_bytes; y++) {
			framebuffer[x][y] =0;
		}
	}
}

void Draw_Pixel(uint16_t x, uint16_t y, uint8_t color) {
	if(x>=640 || y>=400) {
		return;
	}

	uint8_t b_in_row = x>>3;//przeliczam x na konkretny bajt
	uint8_t bit_mask = x % 8;
	uint8_t mask_create  = (0x80>>bit_mask);

	if (color != 0) {
		framebuffer[y][b_in_row] |= mask_create;
	}
	else if (color == 0) {
		framebuffer[y][b_in_row] &= ~(mask_create);
	}

}

void Draw_HLine(uint16_t x, uint16_t y, uint16_t length, uint8_t color) {
	for (int i =0; i<length; i++) {
		Draw_Pixel(x+i, y, color);
	}
}

void Draw_VLine(uint16_t x, uint16_t y, uint16_t length, uint8_t color) {
	for (int i=length; i>=0; i--) {
		Draw_Pixel(x, y+i, color);
	}
}

void Draw_Char(uint16_t x, uint16_t y, char c, uint8_t color) {
	if (c < 32 || c > 127) {
		return;
	}
	uint8_t sign = c-32;// bo tablica zaczyna się od indeksu 0

	for(int row =0; row<8; row++) {
		uint8_t line = font8x8[sign][row];
		for(int col =0; col<8; col++) {
			if((0x80>>col)&line) {
				Draw_Pixel(x+col, y+row, color);
			}
		}
	}

}

void Draw_String(uint16_t x, uint16_t y, const char *str, uint8_t color) {
	while(!(*str == '\0')) {
		Draw_Char(x, y, *str, color);
		x+=9;
		str++;
	}
}

void Draw_Rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint8_t color) {
	Draw_HLine(x, y, w, color);
	Draw_HLine(x, y+h, w, color);
	Draw_VLine(x, y, h, color);
	Draw_VLine(x+w, y, h, color);
}

void Draw_Skeleton() {
	for(int i =10; i<=80; i++) {
		row_bg[i] =  GPIO_BSRR_BS1;
	}
	for(int i =370; i<=395; i++) {
		row_bg[i] =  GPIO_BSRR_BS1;
	}
	for(int i =81; i<=85; i++) {
		row_bg[i] =  GPIO_BSRR_BS0;
	}
	for(int i =365; i<=369; i++) {
		row_bg[i] =  GPIO_BSRR_BS0;
	}

	Draw_Rect(1, 10, 635, 70, 1); // dobre ustawienie poprawic reszte
	Draw_Rect(1, 85, 635, 280, 1);
	Draw_Rect(1, 370, 635, 25, 1);
	Draw_String(15,15, "f(x) = ", 1);
	Draw_String(100, 15, "Wynik: ", 1);
	Draw_String(15, 375, "WYKRES", 1);
	Draw_String(100, 375, "KL05: OK", 1);

	Draw_VLine(320, 85, 280, 1);
	Draw_HLine(1, 225, 635, 1);

	for(int x = 20; x<635; x+=20) {
		Draw_VLine(x, 223, 5, 1);
	}

	for(int y = 85; y<365; y+=20) {
		Draw_HLine(318, y, 5, 1);
	}

	Draw_Char(325, 90, 'Y', 1);
	Draw_Char(627, 229, 'X', 1);


}

int main(void)
{
  Clock_Init_64MHz();
  VGA_Sync_Init();
  VGA_SPI_Init();
  VGA_DMA_Init();

  GPIOA->BSRR = GPIO_BSRR_BR0 | GPIO_BSRR_BR1;

  Clear_Screen();
  Draw_Skeleton();

  while (1)
  {

  }
}




