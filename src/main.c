// TODO
// DODAC SYS TICK
// POTESTOWAC WYRAZENIA
// RAMKA UART DO STM

#include <stdint.h>
#include <math.h>

#include "MKL05Z4.h"

#include "uart.h"
#include "spi.h"

#include "ftoa.h"

//RAMKA odczytu dotyku
/*
od lewej

0   - start
1:3 - pomiar (101 - pomiar x || 001 pomiar y)
4   - rozdzielczosc pomiaru (0 - 12b || 1 - 8b)
5   - typ pomiaru (0 roznicowy)
6:7 - tryb pracy (00 - oszczedzanie || 11 - always on)

*/

#define ramka_x 0b11010000
#define ramka_y 0b10010000

//RAMKA wysylu obrazu 65k || 16b/px
#define kolor_r 0b1111100000000000
#define kolor_g 0b0000011111100000
#define kolor_b 0b0000000000011111


#define r_to_rgb(a)(uint8_t)((a)/8)
#define g_to_rgb(a)(uint8_t)((a)/4)
#define b_to_rgb(a)(uint8_t)((a)/8)

#define kolor_rgb(r,g,b) ((((r_to_rgb(r))<<11)&kolor_r) | (((g_to_rgb(g))<<5)& kolor_g) | ((b_to_rgb(b))&kolor_b))


#define LCD_SPEED 16000000U
#define TOUCH_SPEED 2000000U

//KOMENDY
#define SOFTWARE_RESET      0x01 // po nim trzeba czekac 5ms/120ms dla sleep out
#define READ_DISP_ID        0x04
#define READ_DISP_ID4       0xD3
#define READ_DISP_STATUS    0x09 // 92 strona
#define READ_DISP_PWR_MD    0x0A
#define READ_DISP_PX_FRMT   0x0C
#define READ_DISP_IMG_FRMT  0x0D
#define READ_DISP_SIG_MD    0x0E
#define READ_SELF_DIAG      0x0F
#define DISP_NORMAL_MD      0x13
#define DISP_OFF            0x28
#define DISP_ON             0x29
#define MEMORY_WRITE        0x2C
#define MEMORY_READ         0x2E
#define COLUMN_ADDR         0x2A
#define PAGE_ADDR           0x2B
#define PX_FRMT             0x3A //101 = 16b || 110 = 18b
#define MEMORY_WRITE_CONT   0x3C // zapisanie od ostatniego miejsca
#define SLEEP_OUT           0x11
#define READ_MADCTL         0x0B
#define MADCTL              0x36 //chyba
#define DISP_INV_OFF        0x20
#define DISP_INV_ON         0x21


//PINY
/*

==uart==
TX  B1
RX  B2

==klawa==
B0  SCK
A6  MISO
A7  MOSI

B11 CS-wyswietlacz
A5  CS-dotyk

B10 DC
B6  RESET

*/

#define dotyk_IRQ_pin   12
#define dotyk_CS_pin    5
#define lcd_CS_pin      11
#define lcd_DC_pin      10
#define lcd_RESET_pin   6

volatile uint8_t dotyk_IRQ = 0;
static uint8_t kursor = 30;
static char wyrazenie[64];
uint8_t dlugosc_wyrazenia;

float ax=1;
float ay=1;

float bx=0;
float by=0;

float zmienna_X = 0;
float zmienna_Y = 0;

float dodaj_odejmij(char **cyfra);
float pomnoz_podziel(char **cyfra);
float potega(char **cyfra);
float funkcje(char **cyfra);
float nawiasy(char **cyfra);
float liczba(char **cyfra);

const uint8_t font8x8[95][8] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},   // U+0020 (space)
    { 0x18, 0x3C, 0x3C, 0x18, 0x18, 0x00, 0x18, 0x00},   // U+0021 (!)
    { 0x36, 0x36, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},   // U+0022 (")
    { 0x36, 0x36, 0x7F, 0x36, 0x7F, 0x36, 0x36, 0x00},   // U+0023 (#)
    { 0x0C, 0x3E, 0x03, 0x1E, 0x30, 0x1F, 0x0C, 0x00},   // U+0024 ($)
    { 0x00, 0x63, 0x33, 0x18, 0x0C, 0x66, 0x63, 0x00},   // U+0025 (%)
    { 0x1C, 0x36, 0x1C, 0x6E, 0x3B, 0x33, 0x6E, 0x00},   // U+0026 (&)
    { 0x06, 0x06, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00},   // U+0027 (')
    { 0x18, 0x0C, 0x06, 0x06, 0x06, 0x0C, 0x18, 0x00},   // U+0028 (()
    { 0x06, 0x0C, 0x18, 0x18, 0x18, 0x0C, 0x06, 0x00},   // U+0029 ())
    { 0x00, 0x66, 0x3C, 0xFF, 0x3C, 0x66, 0x00, 0x00},   // U+002A (*)
    { 0x00, 0x0C, 0x0C, 0x3F, 0x0C, 0x0C, 0x00, 0x00},   // U+002B (+)
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C, 0x06},   // U+002C (,)
    { 0x00, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0x00},   // U+002D (-)
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C, 0x00},   // U+002E (.)
    { 0x60, 0x30, 0x18, 0x0C, 0x06, 0x03, 0x01, 0x00},   // U+002F (/)
    { 0x3E, 0x63, 0x73, 0x7B, 0x6F, 0x67, 0x3E, 0x00},   // U+0030 (0)
    { 0x0C, 0x0E, 0x0C, 0x0C, 0x0C, 0x0C, 0x3F, 0x00},   // U+0031 (1)
    { 0x1E, 0x33, 0x30, 0x1C, 0x06, 0x33, 0x3F, 0x00},   // U+0032 (2)
    { 0x1E, 0x33, 0x30, 0x1C, 0x30, 0x33, 0x1E, 0x00},   // U+0033 (3)
    { 0x38, 0x3C, 0x36, 0x33, 0x7F, 0x30, 0x78, 0x00},   // U+0034 (4)
    { 0x3F, 0x03, 0x1F, 0x30, 0x30, 0x33, 0x1E, 0x00},   // U+0035 (5)
    { 0x1C, 0x06, 0x03, 0x1F, 0x33, 0x33, 0x1E, 0x00},   // U+0036 (6)
    { 0x3F, 0x33, 0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x00},   // U+0037 (7)
    { 0x1E, 0x33, 0x33, 0x1E, 0x33, 0x33, 0x1E, 0x00},   // U+0038 (8)
    { 0x1E, 0x33, 0x33, 0x3E, 0x30, 0x18, 0x0E, 0x00},   // U+0039 (9)
    { 0x00, 0x0C, 0x0C, 0x00, 0x00, 0x0C, 0x0C, 0x00},   // U+003A (:)
    { 0x00, 0x0C, 0x0C, 0x00, 0x00, 0x0C, 0x0C, 0x06},   // U+003B (;)
    { 0x18, 0x0C, 0x06, 0x03, 0x06, 0x0C, 0x18, 0x00},   // U+003C (<)
    { 0x00, 0x00, 0x3F, 0x00, 0x00, 0x3F, 0x00, 0x00},   // U+003D (=)
    { 0x06, 0x0C, 0x18, 0x30, 0x18, 0x0C, 0x06, 0x00},   // U+003E (>)
    { 0x1E, 0x33, 0x30, 0x18, 0x0C, 0x00, 0x0C, 0x00},   // U+003F (?)
    { 0x3E, 0x63, 0x7B, 0x7B, 0x7B, 0x03, 0x1E, 0x00},   // U+0040 (@)
    { 0x0C, 0x1E, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x00},   // U+0041 (A)
    { 0x3F, 0x66, 0x66, 0x3E, 0x66, 0x66, 0x3F, 0x00},   // U+0042 (B)
    { 0x3C, 0x66, 0x03, 0x03, 0x03, 0x66, 0x3C, 0x00},   // U+0043 (C)
    { 0x1F, 0x36, 0x66, 0x66, 0x66, 0x36, 0x1F, 0x00},   // U+0044 (D)
    { 0x7F, 0x46, 0x16, 0x1E, 0x16, 0x46, 0x7F, 0x00},   // U+0045 (E)
    { 0x7F, 0x46, 0x16, 0x1E, 0x16, 0x06, 0x0F, 0x00},   // U+0046 (F)
    { 0x3C, 0x66, 0x03, 0x03, 0x73, 0x66, 0x7C, 0x00},   // U+0047 (G)
    { 0x33, 0x33, 0x33, 0x3F, 0x33, 0x33, 0x33, 0x00},   // U+0048 (H)
    { 0x1E, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},   // U+0049 (I)
    { 0x78, 0x30, 0x30, 0x30, 0x33, 0x33, 0x1E, 0x00},   // U+004A (J)
    { 0x67, 0x66, 0x36, 0x1E, 0x36, 0x66, 0x67, 0x00},   // U+004B (K)
    { 0x0F, 0x06, 0x06, 0x06, 0x46, 0x66, 0x7F, 0x00},   // U+004C (L)
    { 0x63, 0x77, 0x7F, 0x7F, 0x6B, 0x63, 0x63, 0x00},   // U+004D (M)
    { 0x63, 0x67, 0x6F, 0x7B, 0x73, 0x63, 0x63, 0x00},   // U+004E (N)
    { 0x1C, 0x36, 0x63, 0x63, 0x63, 0x36, 0x1C, 0x00},   // U+004F (O)
    { 0x3F, 0x66, 0x66, 0x3E, 0x06, 0x06, 0x0F, 0x00},   // U+0050 (P)
    { 0x1E, 0x33, 0x33, 0x33, 0x3B, 0x1E, 0x38, 0x00},   // U+0051 (Q)
    { 0x3F, 0x66, 0x66, 0x3E, 0x36, 0x66, 0x67, 0x00},   // U+0052 (R)
    { 0x1E, 0x33, 0x07, 0x0E, 0x38, 0x33, 0x1E, 0x00},   // U+0053 (S)
    { 0x3F, 0x2D, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},   // U+0054 (T)
    { 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x3F, 0x00},   // U+0055 (U)
    { 0x33, 0x33, 0x33, 0x33, 0x33, 0x1E, 0x0C, 0x00},   // U+0056 (V)
    { 0x63, 0x63, 0x63, 0x6B, 0x7F, 0x77, 0x63, 0x00},   // U+0057 (W)
    { 0x63, 0x63, 0x36, 0x1C, 0x1C, 0x36, 0x63, 0x00},   // U+0058 (X)
    { 0x33, 0x33, 0x33, 0x1E, 0x0C, 0x0C, 0x1E, 0x00},   // U+0059 (Y)
    { 0x7F, 0x63, 0x31, 0x18, 0x4C, 0x66, 0x7F, 0x00},   // U+005A (Z)
    { 0x1E, 0x06, 0x06, 0x06, 0x06, 0x06, 0x1E, 0x00},   // U+005B ([)
    { 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x40, 0x00},   // U+005C (\)
    { 0x1E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x1E, 0x00},   // U+005D (])
    { 0x08, 0x1C, 0x36, 0x63, 0x00, 0x00, 0x00, 0x00},   // U+005E (^)
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF},   // U+005F (_)
    { 0x0C, 0x0C, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00},   // U+0060 (`)
    { 0x00, 0x00, 0x1E, 0x30, 0x3E, 0x33, 0x6E, 0x00},   // U+0061 (a)
    { 0x07, 0x06, 0x06, 0x3E, 0x66, 0x66, 0x3B, 0x00},   // U+0062 (b)
    { 0x00, 0x00, 0x1E, 0x33, 0x03, 0x33, 0x1E, 0x00},   // U+0063 (c)
    { 0x38, 0x30, 0x30, 0x3e, 0x33, 0x33, 0x6E, 0x00},   // U+0064 (d)
    { 0x00, 0x00, 0x1E, 0x33, 0x3f, 0x03, 0x1E, 0x00},   // U+0065 (e)
    { 0x1C, 0x36, 0x06, 0x0f, 0x06, 0x06, 0x0F, 0x00},   // U+0066 (f)
    { 0x00, 0x00, 0x6E, 0x33, 0x33, 0x3E, 0x30, 0x1F},   // U+0067 (g)
    { 0x07, 0x06, 0x36, 0x6E, 0x66, 0x66, 0x67, 0x00},   // U+0068 (h)
    { 0x0C, 0x00, 0x0E, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},   // U+0069 (i)
    { 0x30, 0x00, 0x30, 0x30, 0x30, 0x33, 0x33, 0x1E},   // U+006A (j)
    { 0x07, 0x06, 0x66, 0x36, 0x1E, 0x36, 0x67, 0x00},   // U+006B (k)
    { 0x0E, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x1E, 0x00},   // U+006C (l)
    { 0x00, 0x00, 0x33, 0x7F, 0x7F, 0x6B, 0x63, 0x00},   // U+006D (m)
    { 0x00, 0x00, 0x1F, 0x33, 0x33, 0x33, 0x33, 0x00},   // U+006E (n)
    { 0x00, 0x00, 0x1E, 0x33, 0x33, 0x33, 0x1E, 0x00},   // U+006F (o)
    { 0x00, 0x00, 0x3B, 0x66, 0x66, 0x3E, 0x06, 0x0F},   // U+0070 (p)
    { 0x00, 0x00, 0x6E, 0x33, 0x33, 0x3E, 0x30, 0x78},   // U+0071 (q)
    { 0x00, 0x00, 0x3B, 0x6E, 0x66, 0x06, 0x0F, 0x00},   // U+0072 (r)
    { 0x00, 0x00, 0x3E, 0x03, 0x1E, 0x30, 0x1F, 0x00},   // U+0073 (s)
    { 0x08, 0x0C, 0x3E, 0x0C, 0x0C, 0x2C, 0x18, 0x00},   // U+0074 (t)
    { 0x00, 0x00, 0x33, 0x33, 0x33, 0x33, 0x6E, 0x00},   // U+0075 (u)
    { 0x00, 0x00, 0x33, 0x33, 0x33, 0x1E, 0x0C, 0x00},   // U+0076 (v)
    { 0x00, 0x00, 0x63, 0x6B, 0x7F, 0x7F, 0x36, 0x00},   // U+0077 (w)
    { 0x00, 0x00, 0x63, 0x36, 0x1C, 0x36, 0x63, 0x00},   // U+0078 (x)
    { 0x00, 0x00, 0x33, 0x33, 0x33, 0x3E, 0x30, 0x1F},   // U+0079 (y)
    { 0x00, 0x00, 0x3F, 0x19, 0x0C, 0x26, 0x3F, 0x00},   // U+007A (z)
    { 0x38, 0x0C, 0x0C, 0x07, 0x0C, 0x0C, 0x38, 0x00},   // U+007B ({)
    { 0x18, 0x18, 0x18, 0x00, 0x18, 0x18, 0x18, 0x00},   // U+007C (|)
    { 0x07, 0x0C, 0x0C, 0x38, 0x0C, 0x0C, 0x07, 0x00},   // U+007D (})
    { 0x6E, 0x3B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},   // U+007E (~)
};

typedef struct
{
    uint16_t x0;
    uint16_t y0;
    uint16_t x1;
    uint16_t y1;
    uint16_t kolor_przycisku;
    uint16_t kolor_tekstu;
    char *tekst;
    char znak;

} przycisk_typ;

przycisk_typ przyciski0[] = {
    {20,  80, 61,  121, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "1", '1'},
    {73,  80, 114, 121, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "2", '2'},
    {126, 80, 167, 121, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "3", '3'},
    {179, 80, 220, 121, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "+", '+'},

    {20,  133, 61,  174, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "4", '4'},
    {73,  133, 114, 174, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "5", '5'},
    {126, 133, 167, 174, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "6", '6'},
    {179, 133, 220, 174, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "-", '-'},

    {20,  186, 61,  227, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "7", '7'},
    {73,  186, 114, 227, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "8", '8'},
    {126, 186, 167, 227, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "9", '9'},
    {179, 186, 220, 227, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "x", '*'},

    {20,  239, 61,  280, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "0", '0'},
    {73,  239, 114, 280, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), ",", '.'},
    {126, 239, 167, 280, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "=", '='},
    {179, 239, 220, 280, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "/", '/'},

    {20,  292, 61,  319, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), "alt", 'a'},
    {73,  292, 114, 319, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), "<", '<'},
    {126, 292, 167, 319, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), ">", '>'},
    {179, 292, 220, 319, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), "clr", 'c'}
};

przycisk_typ przyciski1[] = {
    {20,  80, 61,  121, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "sin", 's'},
    {73,  80, 114, 121, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "cos", 'o'},
    {126, 80, 167, 121, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "ln", 'l'},
    {179, 80, 220, 121, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "+", '+'},

    {20,  133, 61,  174, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "e", 'e'},
    {73,  133, 114, 174, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "pi", 'p'},
    {126, 133, 167, 174, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "X", 'X'},
    {179, 133, 220, 174, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "-", '-'},

    {20,  186, 61,  227, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "^", '^'},
    {73,  186, 114, 227, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "sqr", '$'},
    {126, 186, 167, 227, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "Y", 'Y'},
    {179, 186, 220, 227, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "*", '*'},

    {20,  239, 61,  280, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "(", '('},
    {73,  239, 114, 280, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), ")", ')'},
    {126, 239, 167, 280, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "=", '='},
    {179, 239, 220, 280, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "/", '/'},

    {20,  292, 61,  319, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), "alt", 'a'},
    {73,  292, 114, 319, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), "<", '<'},
    {126, 292, 167, 319, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), ">", '>'},
    {179, 292, 220, 319, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), "clr", 'c'}
};

przycisk_typ przyciski2[] = {
    {170, 285, 195, 310, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), "+", '+'},
    {205, 285, 230, 310, kolor_rgb(255, 94, 0), kolor_rgb(1,1,1), "-", '-'}
};

/**
 * @brief Zatrzymuje MCU przed wykonywaniem dalszej części programu
 * 
 * @param[in] czas Ilość czasu, na którą MCU jest zatrzymany wyrażona w milisekundach
 * 
 * @warning Obecnie niepracyzyjne, trzeba wymienić na systick
 */
void opoznienie_ms(uint32_t czas)
{
    while (czas--)
    {
        for (volatile uint32_t i = 0; i < 10000; i++);
    }
}

float liczba(char **cyfra)
{
    float wynik = 0;
    float mnoznik = 0.1f;
    char znak = **cyfra;
    if(znak=='-'){(*cyfra)++;}
    while(**cyfra >= '0' && **cyfra <='9')
    {
        wynik = wynik * 10 + (**cyfra - '0');
        (*cyfra)++;

        if (**cyfra == '.')
        {
            (*cyfra)++;
            while(**cyfra >= '0' && **cyfra <= '9')
            {
                wynik = wynik + ( (**cyfra - '0') * mnoznik);
                mnoznik*=0.1f;
                (*cyfra)++;
            }
        }
    }
    if(**cyfra == 'X')
    {
        (*cyfra)++;
        wynik = zmienna_X;
    }
    if(**cyfra == 'Y')
    {
        (*cyfra)++;
        wynik = zmienna_Y;
    }

    if (znak == '-') {return -wynik;}
    return wynik;
}

float dodaj_odejmij(char **cyfra)
{
    float a = pomnoz_podziel(cyfra);

    while(**cyfra == '+' || **cyfra == '-')
    {
        char znak = **cyfra;
        (*cyfra)++;
        float b = pomnoz_podziel(cyfra);

        if (znak=='+'){a=a+b;}
        else {a=a-b;}
    }
    return a;
}

float pomnoz_podziel(char **cyfra)
{
    float a = potega(cyfra);

    while(**cyfra == '*' || **cyfra == '/')
    {
        char znak = **cyfra;
        (*cyfra)++;
        float b = potega(cyfra);

        if (znak=='*'){a=a*b;}
        else {a=a/b;}
    }
    return a;
}

float potega(char **cyfra)
{
    if (**cyfra == '-'){(*cyfra)++; return -potega(cyfra);}

    float a = funkcje(cyfra);

    while(**cyfra == '^')
    {
        (*cyfra)++;
        float b = funkcje(cyfra);

        a = powf(a,b);
    }
    return a;
}

float funkcje(char **cyfra)
{
    if(**cyfra == '-'){(*cyfra)++; return -funkcje(cyfra);}

    if(**cyfra == 's')
    {
        (*cyfra)++;
        if (**cyfra == 'i')
        {
            (*cyfra)+=2;
            float a = nawiasy(cyfra);
            return sinf(a);
        }
        (*cyfra)+=3;
        float a = nawiasy(cyfra);
        return sqrtf(a);
    }

    if(**cyfra == 'c')
    {
        (*cyfra)+=3;
        float a = nawiasy(cyfra);
        return cosf(a);
    }

    if(**cyfra == 'l')
    {
        (*cyfra)+=2;
        float a = nawiasy(cyfra);
        return logf(a);
    }
    return nawiasy(cyfra);
}

float nawiasy(char **cyfra)
{
    if(**cyfra == '(')
    {
        (*cyfra)++;
        float a = dodaj_odejmij(cyfra);

        if (**cyfra == ')')
        {
            (*cyfra)++;
            return a;
        }
    }
    return liczba(cyfra);
}

void GPIO_init()
{
    // dotyk CS
    SIM->SCGC5 |= SIM_SCGC5_PORTA_MASK;
    PORTA->PCR[dotyk_CS_pin] |= PORT_PCR_MUX(1);
    PTA->PSOR = (1<<dotyk_CS_pin);
    PTA->PDDR |= (1<<dotyk_CS_pin);

    // dotyk IRQ
    PORTA->PCR[dotyk_IRQ_pin] = PORT_PCR_MUX(1) | PORT_PCR_IRQC(0xa) | PORT_PCR_PE_MASK | PORT_PCR_PS_MASK ;		//0x8 - poziom "0"; 0x9 - zbocze narastające; 0xa - zbocze opadające; 0xb - obydwa zbocza
	PTA->PDDR &= ~(1<<dotyk_IRQ_pin);
    PORTA->ISFR = (1<<dotyk_IRQ_pin);
    NVIC_SetPriority(PORTA_IRQn, 3);
	NVIC_ClearPendingIRQ(PORTA_IRQn);
	NVIC_EnableIRQ(PORTA_IRQn);
    __enable_irq();

    // lcd cs
    SIM->SCGC5 |= SIM_SCGC5_PORTB_MASK;
    PORTB->PCR[lcd_CS_pin] |= PORT_PCR_MUX(1);
    PTB->PSOR = (1<<lcd_CS_pin);
    PTB->PDDR |= (1<<lcd_CS_pin);

    // lcd dc
    PORTB->PCR[lcd_DC_pin] |= PORT_PCR_MUX(1);
    PTB->PSOR = (1<<lcd_DC_pin);
    PTB->PDDR |= (1<<lcd_DC_pin);

    // lcd reset
    PORTB->PCR[lcd_RESET_pin] |= PORT_PCR_MUX(1);
    PTB->PSOR = (1<<lcd_RESET_pin);
    PTB->PDDR |= (1<<lcd_RESET_pin);
}

void dotyk_on()
{
    PTA->PCOR = (1<<dotyk_CS_pin);
}

void dotyk_off()
{
    PTA->PSOR = (1<<dotyk_CS_pin);
}
/**
 * @brief Odczytuje współrzędną dotyku,
 * a następnie zwraca nieskalibrowane miejsce dotyku
 * 
 * @param ramka Wybiera czy sprawdzana jest współzedną X czy Y
 * @return uint16_t Współrzędna dotyku wyrażona w nieokreślonej jednostce
 */
uint16_t dotyk_odczyt(uint8_t ramka)
{
    uint8_t MSB;
    uint8_t LSB;

    dotyk_on();

    spi_master_write(ramka);
    MSB = spi_master_write(0x00);
    LSB = spi_master_write(0x00);
    uint16_t wynik = (MSB<<8)+LSB;

    wynik >>=3; // XPT wysyla wynik justowany do prawej z 1 pustym bitem na poczatku

    dotyk_off();

    return wynik;
}
/**
 * @brief Odczytuje współrzędną dotyku, kalibruje ją,
 * a następnie zwraca pozycję naciśniętego piksela
 * 
 * @param ramka Wybiera czy sprawdzana jest współzedną X czy Y
 * @return uint16_t Współrzędna dotyku wyrażona w pikselach wyświetlacza
 */
uint16_t dotyk_odczyt_k(uint8_t ramka)
{
    uint16_t raw = dotyk_odczyt(ramka);
    float pozycja=1;

    if(ramka == ramka_x)
    {

        pozycja=(raw - bx)/ax;
        if (pozycja<0){pozycja = 0;}
        if (pozycja>239){pozycja = 239;}
    }
    if(ramka == ramka_y)
    {
        pozycja=(raw - by)/ay;
        if (pozycja<0){pozycja = 0;}
        if (pozycja>319){pozycja = 319;}
    }
    return (uint16_t) pozycja;
}

void dotyk_kasuj_flagi()
{
    NVIC_ClearPendingIRQ(PORTA_IRQn);
    PORTA->ISFR = (1 << dotyk_IRQ_pin);
    dotyk_IRQ = 0;
}

/**
 * @brief Blokuje działanie kontrolera do momentu dotknięcia wyświetlacza
 * 
 */
void czekaj_na_dotyk()
{
    while (1)
    {
        if (dotyk_IRQ)
        {
            for (volatile uint32_t d = 0; d < 50000; d++);

            if (!(PTA->PDIR & (1 << dotyk_IRQ_pin)))
            {
                dotyk_kasuj_flagi();
                return;
            }
            dotyk_kasuj_flagi();
        }
    }
}
/**
 * @brief Obsługuje przerwania sprzętowe dotyku
 * 
 * @warning Wyświetlacz po każdym odczycie generuje kolejne przerwanie,
 * więc jego flagę trzeba dodatkowo czyścić po odczycie
 * 
 */
void PORTA_IRQHandler(void)
{
    if(PORTA->ISFR & (1<<dotyk_IRQ_pin))
    {
        dotyk_IRQ = 1;
        PORTA->ISFR = (1<<dotyk_IRQ_pin);
        NVIC_ClearPendingIRQ(PORTA_IRQn);
    }
}

void lcd_on()
{
    PTB->PCOR = (1<<lcd_CS_pin);
}

void lcd_off()
{
    PTB->PSOR = (1<<lcd_CS_pin);
}

void lcd_command_mode()
{
    PTB->PCOR = (1<<lcd_DC_pin);
}

void lcd_data_mode()
{
    PTB->PSOR = (1<<lcd_DC_pin);
}

void lcd_wyslanie_komendy(uint8_t komenda)
{
    dotyk_off();
    lcd_on();
    lcd_command_mode();
    spi_master_write(komenda);
    lcd_off();
}

void lcd_wyslanie_danej(uint8_t dana)
{
    dotyk_off();
    lcd_on();
    lcd_data_mode();
    spi_master_write(dana);
    lcd_off();
}

/**
 * @brief Wysyła komendę do wyświetlacza i odbiera informacje zwrotne
 * 
 * @param komenda Kod wysłany do kontrolera
 * @param zwrot Informacje zwracane przez wyświetlacz 
 */
void lcd_odczyt_komendy(uint8_t komenda, uint8_t *zwrot)
{
    dotyk_off();
    lcd_on();

    lcd_command_mode();
    spi_master_write(komenda);
    lcd_data_mode();

    uint8_t id_temp[4];

    id_temp[0] = spi_master_write(0x00); // pierwszy bit tego bajtu jest dummy
    id_temp[1] = spi_master_write(0x00);
    id_temp[2] = spi_master_write(0x00);
    id_temp[3]= spi_master_write(0x00); // tylko 1 bit

    lcd_off();

    zwrot[0] = (uint8_t)((id_temp[0] << 1) | (id_temp[1] >> 7));
    zwrot[1] = (uint8_t)((id_temp[1] << 1) | (id_temp[2] >> 7));
    zwrot[2] = (uint8_t)((id_temp[2] << 1) | (id_temp[3] >> 7));
}

void lcd_reset()
{
    PTB->PSOR = (1<<lcd_RESET_pin);
    opoznienie_ms(5);
    PTB->PCOR = (1<<lcd_RESET_pin);
    opoznienie_ms(20);
    PTB->PSOR = (1<<lcd_RESET_pin);
    opoznienie_ms(150);
}

void lcd_init()
{
    lcd_reset();                            opoznienie_ms(120);
    lcd_wyslanie_komendy(SOFTWARE_RESET);   opoznienie_ms(120);
    lcd_wyslanie_komendy(SLEEP_OUT);        opoznienie_ms(120);
    lcd_wyslanie_komendy(PX_FRMT);          lcd_wyslanie_danej(0x55);
    lcd_wyslanie_komendy(MADCTL);           lcd_wyslanie_danej(0x48);
    lcd_wyslanie_komendy(DISP_ON);
}

/**
 * @brief Rysuje na ekranie prostokąt
 *
 * @param x0 Lewa współrzędna krawędzi prostokąta
 * @param y0 Górna współrzędna krawędzi prostokąta
 * @param x1 Prawa współrzędna krawędzi prostokąta
 * @param y1 Dolna współrzędna krawędzi prostokąta
 * @param kolor W formacie RGB 565
 */
void lcd_prostokat(uint16_t x0, uint16_t y0,uint16_t x1,uint16_t y1,uint16_t kolor) //239 x 319
{
    lcd_wyslanie_komendy(COLUMN_ADDR);
    lcd_wyslanie_danej(x0>>8); lcd_wyslanie_danej(x0 & 0xff);
    lcd_wyslanie_danej(x1>>8); lcd_wyslanie_danej(x1 & 0xff);

    lcd_wyslanie_komendy(PAGE_ADDR);
    lcd_wyslanie_danej(y0>>8); lcd_wyslanie_danej(y0 & 0xff);
    lcd_wyslanie_danej(y1>>8); lcd_wyslanie_danej(y1 & 0xff);

    uint32_t ilosc_px = (uint32_t)(x1-x0+1)*(y1-y0+1);

    lcd_wyslanie_komendy(MEMORY_WRITE);

    dotyk_off();
    lcd_on();
    lcd_data_mode();
    while(ilosc_px --)
    {
        spi_master_write(kolor>>8);
        spi_master_write(kolor&0xff);
    }
    lcd_off();
}

/**
 * @brief Wyświetla na wyświetlaczu pojedynczy znak
 *
 * @param x Współrzędna x znaku
 * @param y Współrzędna y znaku
 * @param znak Znak jaki ma zostać narysowany
 * @param kolor_znaki W formacie RGB 565s
 * @param kolor_tla W formacie RGB 565
 */
void lcd_znak(uint16_t x, uint16_t y, char znak, uint16_t kolor_znaku, uint16_t kolor_tla)
{
    lcd_wyslanie_komendy(COLUMN_ADDR);
    lcd_wyslanie_danej(x>>8); lcd_wyslanie_danej(x & 0xff);
    lcd_wyslanie_danej((x+7)>>8); lcd_wyslanie_danej((x+7) & 0xff);

    lcd_wyslanie_komendy(PAGE_ADDR);
    lcd_wyslanie_danej(y>>8); lcd_wyslanie_danej(y & 0xff);
    lcd_wyslanie_danej((y+7)>>8); lcd_wyslanie_danej((y+7) & 0xff);

    lcd_wyslanie_komendy(MEMORY_WRITE);

    uint8_t znak_id = (uint8_t) znak - ' ';
    if (znak_id >94)
    {
        znak_id = 31;
    }

    uint8_t bit =  0b00000001;

    dotyk_off();
    lcd_on();
    lcd_data_mode();

    for(uint8_t pasek=0; pasek<8; pasek++)
    {
        bit =  0b00000001;
        while (bit)
        {
            if(font8x8[znak_id][pasek] & bit)
            {
                spi_master_write(kolor_znaku>>8);
                spi_master_write(kolor_znaku&0xff);
            }
            else
            {
                spi_master_write(kolor_tla>>8);
                spi_master_write(kolor_tla&0xff);
            }
            bit<<=1;
        }
    }
    lcd_off();
}

/**
 * @brief Wyświetla na wyświetlaczu podany tekst
 *
 * @param x Współrzędna x początku tekstu
 * @param y Współrzędna y tekstu
 * @param tekst Wskaźnik na tablice char zawierającą tekst
 * @param kolor_tekstu W formacie RGB 565
 * @param kolor_tla W formacie RGB 565
 */

void lcd_tekst(uint16_t x, uint16_t y, const char *tekst, uint16_t kolor_tekstu, uint16_t kolor_tla)
{
    while(*tekst !='\0')
    {
        lcd_znak(x,y,*tekst, kolor_tekstu, kolor_tla);
        x+=8;
        tekst++;
    }
}

/**
 * @brief Rysuje pojedynczy przycisk
 *
 * @param przycisk Obiekt typu "przycisk_typ", który ma zostać narysowany
 */

void rysuj_przycisk(przycisk_typ przycisk)
{
    uint8_t i=0;
    lcd_prostokat(przycisk.x0, przycisk.y0, przycisk.x1, przycisk.y1, przycisk.kolor_przycisku);
    while(przycisk.tekst[i] !='\0'){i++;}
    lcd_tekst(przycisk.x0 + (przycisk.x1-przycisk.x0+4-8*i)/2, (przycisk.y0+przycisk.y1)/2 - 2, przycisk.tekst, przycisk.kolor_tekstu, przycisk.kolor_przycisku);
}

/**
 * @brief Rysuje punkt kalibracyjny i pobiera zapisane współrzędne dotyku
 *
 * @note Blokuje MCU do czasu naciśnięcia na ekran
 *
 * @param[in] x Współrzędna x rysowanego punktu
 * @param[in] y Współrzędna y rysowanego punktu
 * @param[out] x_kal Współrzędna x miejsca dotyku
 * @param[out] y_kal Współrzędna y miejsca dotyku
 */
void punkt_kalibracyjny(uint16_t x, uint16_t y, uint16_t *x_kal, uint16_t *y_kal)
{
    uart_print("kalibracja, dotknij punktu\r\n");

    dotyk_kasuj_flagi();
    lcd_prostokat(x-10,y-10,x+10,y+10, kolor_r);

    czekaj_na_dotyk();

    *x_kal = dotyk_odczyt(ramka_x);
    *y_kal = dotyk_odczyt(ramka_y);

    dotyk_kasuj_flagi();

    while(!(PTA->PDIR & (1 << dotyk_IRQ_pin)));
    opoznienie_ms(50);

    lcd_prostokat(x-10,y-10,x+10,y+10, kolor_g);

    dotyk_kasuj_flagi();
}

void rysuj_hud()
{
    lcd_prostokat(0, 0, 239, 319, kolor_rgb(1,1,1));

    lcd_prostokat(20, 20, 220, 60, kolor_rgb(255, 162, 0));

    lcd_prostokat(22, 22, 218, 58, kolor_rgb(255,255,255));

    for(uint8_t i = 0; i<20; i++)
    {
        rysuj_przycisk (przyciski0[i]);
    }

}

/**
 * @brief Dopisuje na koniec zmiennej globalnej wyrazenia zawartość tablicy
 * i dorysowywuje to na ekran.
 *
 * @note Kończy wyrażenie znakiem końca stringa '\0'
 *
 * @param[in] znak Wskaźnik na tablicę znaków, które mają być dopisane
 */
void dopisz_do_wyrazenia(char *znak)
{
    while(*znak!='\0')
    {
        lcd_znak(kursor, 40, *znak, kolor_rgb(1,1,1), kolor_rgb(255,255,255));
        wyrazenie[dlugosc_wyrazenia] = *znak;
        znak++;
        dlugosc_wyrazenia++;
        kursor +=8;
    }
    wyrazenie[dlugosc_wyrazenia] = '\0';
}
/**
 * @brief Rysuje czarne tło i osie wykresu
 *
 */
void wykres_layout()
{
    lcd_prostokat(0, 0, 239, 319, kolor_rgb(1,1,1));
    lcd_prostokat(119, 0, 119, 319, kolor_rgb(255,255,255));
    lcd_prostokat(0, 159, 239, 159, kolor_rgb(255,255,255));

    rysuj_przycisk(przyciski2[0]);
    rysuj_przycisk(przyciski2[1]);

    int8_t podzialka = -120;

    for(uint8_t i = 0; i<=239; i++)
    {
        podzialka+=1;

        if (podzialka % 10 == 0)
        {
            lcd_prostokat(i, 158, i, 160, kolor_rgb(255,255,255));
            lcd_prostokat(118, 40+i, 120, 40+i, kolor_rgb(255,255,255));
        }
    }
}
/**
 * @brief Rysuje wykres w 2 osiach
 *
 * @param zoom Zarządza zakresem rysowania wykresu
 */
void wykres(uint8_t zoom)
{
    wykres_layout();

    uint16_t px, py;
    float wynik = 0;

    zmienna_X = -12.0f/zoom;

    for(uint8_t i = 0; i<=239; i++)
    {
        zmienna_X+=0.1f/zoom;

        char *wyrazenie_wsk = wyrazenie;
        wynik = zoom*10*dodaj_odejmij(&wyrazenie_wsk);

        if (!(wynik < 159 && wynik > -159)){continue;}

        uint8_t kolor=255;

        if (wynik <0) {kolor = -wynik;}
        if (wynik >=0) {kolor = wynik;}

        lcd_prostokat(i, 159 - wynik, i, 159-wynik, kolor_rgb(255, 241-kolor*3/2, kolor*3/2));
    }
}

/**
 * @brief Rysuje wykres w 3 osiach
 *
 * @param zoom Zarządza zakresem rysowania wykresu
 */
void wykres_3d(uint8_t zoom)
{
    wykres_layout();

    float wynik = 0;
    zmienna_Y = 7.0f/zoom;

    for(int8_t y_px = -70; y_px<70; y_px++)
    {
        zmienna_X = -7.0f/zoom;
        for(int8_t x_px = -70; x_px<70; x_px++)
        {
            char *wyrazenie_wsk = wyrazenie;
            wynik = zoom*10*dodaj_odejmij(&wyrazenie_wsk);
            zmienna_X+=0.1f/zoom;

            if (wynik != wynik){continue;}

            int16_t x_offset = x_px - y_px;
            int16_t y_offset = (int16_t)wynik -y_px;

            if (x_offset >119 || x_offset <-119 || y_offset >159 || y_offset <-159){continue;}

            uint8_t kolor=255;

            if (wynik > 159) {wynik = 159;}
            if (wynik < -159) {wynik = -159;}

            if (wynik <0) {kolor = -wynik;}
            if (wynik >=0) {kolor = wynik;}

            if (y_px <= -65 || y_px >= 65)
            {
                lcd_prostokat(119+x_offset, 159-y_offset, 119+x_offset, 159-y_offset, kolor_rgb(0,0,255));
                continue;
            }
            lcd_prostokat(119+x_offset, 159-y_offset, 119+x_offset, 159-y_offset, kolor_rgb(255, 255-kolor*8/5, kolor*8/5));

            //lcd_prostokat(119+x_offset, 159-y_offset+1, 119+x_offset, 319, kolor_rgb(1,1,1));
        }
        zmienna_Y -=0.1f/zoom;
    }
}

/**
 * @brief Wywołuje odpowiednią funkcje rysowania wykresu o danym przybliżeniu,
 * Rysuje przyciski do zarządzania przybliżeniem.
 *
 * @param zoom Parametr sterujący zakresem rysowania funkcji
 * @param wymiary Wybiera ilość osi wykresu [2|3]
 */
void rysuj_funkcje(uint8_t zoom, uint8_t wymiary)
{
    uint16_t px, py;
    while(1)
    {
        uint8_t klikniety = 0;
        if (wymiary == 2){wykres(zoom);}
        else {wykres_3d(zoom);}

        dotyk_kasuj_flagi();

        while(1)
        {
            czekaj_na_dotyk();
            spi_init(SPI_MODE_0,TOUCH_SPEED,SPI_SIDE_MASTER);
            px = dotyk_odczyt_k(ramka_x);
            py = dotyk_odczyt_k(ramka_y);
            spi_init(SPI_MODE_0,LCD_SPEED,SPI_SIDE_MASTER);

            for (uint8_t i = 0; i<2; i++)
            {
                if (px >= przyciski2[i].x0 && px <= przyciski2[i].x1 && py >= przyciski2[i].y0 && py <= przyciski2[i].y1)
                {
                    if (przyciski2[i].znak == '+' && zoom <254) {zoom+=2;}
                    if (przyciski2[i].znak == '-' && zoom > 2) {zoom-=2;}
                    klikniety = 1;
                    dotyk_kasuj_flagi();
                }
            }
            if (!klikniety)
            {
                dotyk_kasuj_flagi();
                rysuj_hud();
                return;
            }
            else{break;}
        }
    }
}


/**
 * @brief Wykonuje kalibracje dotyku na podstawie 4 punktów
 * Wyznacza współczynniki funkcji liniowej
 * na wspólrzędne ekranu  wyrażone w pikselach
 * @note Po zakończeniu kalibracji ustawia częstotliwośc
 * zgodnie ze stałą LCD_SPEED
 */
void kalibracja()
{
    // dopisz_do_wyrazenia("X^2+Y^2-10");
    // wykres_3d(1);
    // while(1);

    uint16_t y1, y2, y3, y4;
    uint16_t x1, x2, x3, x4;

    przycisk_typ informacja1 = {70, 132, 170, 148, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "KALIBRACJA", '?'};
    przycisk_typ informacja2 = {30, 152, 210, 168, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "dotknij i przytrzymaj", '?'};
    przycisk_typ informacja3 = {60, 172, 180, 188, kolor_rgb(255, 162, 0), kolor_rgb(1,1,1), "czerwone pole", '?'};

    rysuj_przycisk(informacja1);
    rysuj_przycisk(informacja2);
    rysuj_przycisk(informacja3);

    punkt_kalibracyjny(30,30, &x1, &y1);
    punkt_kalibracyjny(210,30, &x2, &y2);
    punkt_kalibracyjny(30,290, &x3, &y3);
    punkt_kalibracyjny(210,290, &x4, &y4);

    float raw_x_l = (x1 + x3)/2.0f;
    float raw_x_p = (x2 + x4)/2.0f;
    float raw_y_g = (y1 + y2)/2.0f;
    float raw_y_d = (y3 + y4)/2.0f;

    ax = (raw_x_p-raw_x_l)/(210-30);
    bx = raw_x_l - ax*30;
    ay = (raw_y_d-raw_y_g)/(290-30);
    by = raw_y_g - ay*30;

    // raw = wsp * px + offset
    // wsp jednego punktu = (raw - offset)/px
    // px = (raw-offset)/wsp

    spi_init(SPI_MODE_0,LCD_SPEED,SPI_SIDE_MASTER);
}

/**
 * @brief funkcja rysująca przyciski ze struktury przycisk_typ
 *
 * @param[in] strona wybiera tablice przycisków, które mają być narysowane
 */
void rysuj_klawiature(uint8_t strona)
{
    if(strona==0)
    {
        for(uint8_t i = 0; i<20; i++)
        {
            rysuj_przycisk (przyciski0[i]);
        }
        return;
    }

    for(uint8_t i = 0; i<20; i++)
    {
        rysuj_przycisk (przyciski1[i]);
    }
}

void wyczysc_kalk()
{
    lcd_prostokat(20, 20, 220, 60, kolor_rgb(255, 162, 0));
    lcd_prostokat(22, 22, 218, 58, kolor_rgb(255,255,255));
}

/**
 * @brief Oblicza wartość wyrazenia zawartej w stałej globalnej "wyrazenie"
 *
 * @note wynik zapisywany jest w zmiennej globalnej "wyrazenie"
 *
 */

void policz()
{
    char *wyrazenie_wsk = wyrazenie;
    float wynik;
    char wynik_s[24];

    wyrazenie[dlugosc_wyrazenia]='\0';

    wynik = dodaj_odejmij(&wyrazenie_wsk);

    ftoa(wynik, wynik_s, 4);

    uint8_t i = 0;

    while(wynik_s[i]!='\0'){i++;}
    i--;
    for(; i>0; i--)
    {
        if(wynik_s[i]!='0'){break;}
        wynik_s[i] = '\0';
    }

    if(wynik_s[i]=='.'){wynik_s[i]='\0';}

    wyczysc_kalk();
    dlugosc_wyrazenia = 0;
    kursor = 30;

    dopisz_do_wyrazenia(wynik_s);
}


/**
 * @brief Odczytuje dane o dotyku i porównuje je ze współrzędnymi przycisków.
 * a następnie wykonuje przypisaną do nich akcjie
 *
 */
void przycisk_skan()
{
    uint16_t px, py;

    spi_init(SPI_MODE_0,TOUCH_SPEED,SPI_SIDE_MASTER);

    px = dotyk_odczyt_k(ramka_x);
    py = dotyk_odczyt_k(ramka_y);

    spi_init(SPI_MODE_0,LCD_SPEED,SPI_SIDE_MASTER);

    static uint8_t strona = 0;

    char znak='\0';

    for(uint8_t i=0; i<20; i++)
    {
        if (px >= przyciski0[i].x0 && px <= przyciski0[i].x1 && py >= przyciski0[i].y0 && py <= przyciski0[i].y1)
        {

            if (strona == 0)
            {
                znak = przyciski0[i].znak;
            }

            if (strona == 1)
            {
                znak = przyciski1[i].znak;
            }

            if(znak == '=')
            {
                i=0;

                while(wyrazenie[i]!= '\0')
                {
                    if(wyrazenie[i]=='Y'){
                        rysuj_funkcje(1,3);

                        strona = 0;
                        dlugosc_wyrazenia = 0;
                        kursor = 30;
                        wyrazenie[0]='\0';

                        return;
                    }
                    i++;
                }

                i=0;

                while(wyrazenie[i]!= '\0')
                {
                    if(wyrazenie[i]=='X'){
                        rysuj_funkcje(10,2);

                        strona = 0;
                        dlugosc_wyrazenia = 0;
                        kursor = 30;
                        wyrazenie[0]='\0';

                        return;
                    }
                    i++;
                }
                policz();
                return;
            }

            if(znak == 'c')
            {
                wyczysc_kalk();
                wyrazenie[0]='\0';
                kursor = 30;
                dlugosc_wyrazenia = 0;
                return;
            }

            if(znak == 'a')
            {
                strona = !strona;
                rysuj_klawiature(strona);
                return;
            }

            if(znak == '<')
            {
                if (!dlugosc_wyrazenia ){return;}

                kursor-=8;
                dlugosc_wyrazenia--;
                return;
            }

            if(znak == '>')
            {
                if (wyrazenie[dlugosc_wyrazenia] == '\0' ){return;}

                kursor+=8;
                dlugosc_wyrazenia++;
                return;
            }

            if(znak == 's')
            {
                dopisz_do_wyrazenia("sin(");
                return;
            }

            if(znak == 'o')
            {
                dopisz_do_wyrazenia("cos(");
                return;
            }

            if(znak == 'l')
            {
                dopisz_do_wyrazenia("ln(");
                return;
            }

            if(znak == 'p')
            {
                dopisz_do_wyrazenia("3.14");
                return;
            }

            if(znak == 'e')
            {
                dopisz_do_wyrazenia("2.72");
                return;
            }

            if(znak == '$')
            {
                dopisz_do_wyrazenia("sqrt(");
                return;
            }

            char znak_s[2] = {znak, '\0'};
            dopisz_do_wyrazenia(znak_s);
            return;

        }
    }
}

/**
 * @brief Inicjalizuje piny GPIO, UART, SPI oraz wyświetlacz, dodatkowo wywołuje kalibracje
 * czujnika dotyku
 */
void init_all()
{
    GPIO_init();

    uart_status_t status;

    status = uart_init
    (
        115200,
        UART_PTB2_RX,
        UART_PTB1_TX
    );

    if (status != UART_OK)
    {
        while (1);
    }

    spi_status_t spi_status;

    spi_status = spi_init
    (
        SPI_MODE_0,
        TOUCH_SPEED,
        SPI_SIDE_MASTER
    );

    if (spi_status != SPI_OK)
    {
        uart_print("Blad konfiguracji SPI");
        while (1);
    }

    lcd_init();

    kalibracja();

}

void usun_kursor()
{
    lcd_prostokat(kursor, 50 , kursor+8, 53, kolor_rgb(255, 255, 255));
}

void rysuj_kursor()
{
    lcd_prostokat(kursor, 50 , kursor+8, 53, kolor_rgb(255, 94, 0));
}

int main(void)
{
    init_all();
    rysuj_hud();
    rysuj_kursor();

    while (1)
    {
        czekaj_na_dotyk();

        usun_kursor();
        przycisk_skan();
        rysuj_kursor();

        dotyk_kasuj_flagi();
    }
}