
//testy


#include <stdint.h>
#include <math.h>

#include "MKL05Z4.h"

#include "uart.h"
#include "spi.h"

#include "ftoa.h"


uint16_t stoi(char *znak)
{
    
    uint16_t wynik = 0;

    while(*znak != '\0')
    {
        wynik = wynik * 10 + (*znak -'0');
        znak++;
    }
    return wynik;

}

void itos(uint16_t liczba, char *string)
{   
    if(liczba==0){*string='0'; string++; *string='\0';}
    uint16_t i=1;

    while(!((liczba/(10000/i))%10)){i*=10;}

    for(i; i<=10000; i*=10)
    {
        *string ='0'+(liczba/(10000/i))%10;
        string++;
    }

    *string ='\0';
}

char *podmien(char *podmieniana, char *podmieniajaca)
{

    while(*podmieniajaca != '\0')
    {
        *podmieniana = *podmieniajaca;
        podmieniana++;
        podmieniajaca++;
    }

    *podmieniana = '\0';

    return podmieniana;

}

uint8_t znajdz(char *znak, char symbol, char* liczba_a, char *liczba_b, char **poczatek, char **koniec)
{
    uint8_t i = 0;
    char temp[20];

    while (*znak != '\0')
    {
        temp[i]=*znak;
        
        if (*znak == '+' || *znak == '-' || *znak == '*' || *znak == '/' || *znak=='^')
        {
            if(*znak != symbol)
            {
                i=-1;
            }
            else
            {
                *poczatek = znak - i;

                temp[i]='\0';

                i=0;
                
                while(temp[i] != '\0')
                {   
                    *liczba_a = temp[i];
                    liczba_a++;
                    i++;
                }

                *liczba_a = '\0';

                znak++;
                while(*znak != '+' && *znak != '-' && *znak != '*' && *znak != '/' && *znak != '^')
                {
                    *liczba_b = *znak;
                    liczba_b++;
                    znak++;
                }

                *liczba_b='\0';

                *koniec = znak;

                return 1;
            }
        }
        znak++;
        i++;
    }
    return 0;
}

uint8_t nawias(char *znak)
{

    char nawias[16];
    while (*znak != '\0')
    {
        if (*znak == '(')
        {   
            char *poczatek_nawiasu = znak;
            znak++;
            uint8_t poziom = 1;
            uint16_t i = 0;
            char temp[17];
            while (1)
            {   
                if (*znak == '\0'){return 2;}
                if (*znak == '('){poziom++;}
                if (*znak == ')'){poziom--;}         
                if(!poziom)
                {
                    nawias[i] = '\0';
                    policz(nawias);
                    
                    i=0;
                    znak++;
                    while(*znak != '\0')
                    {
                    temp[i]=*znak;
                    i++;
                    znak++;
                    }
                    temp[i]='\0';

                    i=0;
                    while(nawias[i] != '\0')
                    {
                        *poczatek_nawiasu=nawias[i];
                        i++;
                        poczatek_nawiasu++;
                    }

                    i=0;
                    while(temp[i] != '\0')
                    {
                        *poczatek_nawiasu = temp[i];
                        i++;
                        poczatek_nawiasu++;
                    }
                    
                    return 1;
                }
                nawias[i] =*znak;
                znak++;
                i++;
            }
        }
        znak++;
    }
    return 0;
}

uint8_t potega(char *znak)
{
    char temp[20];
    char liczba_a[20];
    char liczba_b[20];
    char *poczatek;
    char *koniec;

    if (!znajdz(znak, '^', liczba_a, liczba_b, &poczatek, &koniec)){return 0;};

    uint16_t dol = stoi(liczba_a);
    uint16_t gora = stoi(liczba_b);
    uint16_t wynik = 1;

    for(gora; gora>=1; gora--)
    {
        wynik *= dol;
    }

    char wynik_s[6];
    itos(wynik, wynik_s);

    podmien(temp, koniec);

    char *next = podmien(poczatek, wynik_s);

    podmien(next, temp);

    return 1;

}

uint8_t mno_dzie(char* znak)
{

}

void policz(char wyrazenie[])
{

    nawias(wyrazenie);
    potega(wyrazenie);
    mno_dzie(wyrazenie);

}

/*
if (0){ // testy funkcji

    char rownania[20][32] =
    {
        "2+2",
        "2+2*2",
        "10-3+2",
        "10/2*3",
        "2*(3+4)",
        "(2+3)*(4+5)",
        "6*(2+2)+3^3",
        "2^3+4",
        "2+3^2*2",
        "(1+2)*(3+4)",
        "100/4/5",
        "20-5-3",
        "2.5*4",
        "0.5+0.25",
        "-3+5",
        "5*-2",
        "5--2",
        "(-3+5)*2",
        "2^(1+2)",
        "2*(3+(4*5))"
    };
  
    for(uint8_t i =0; i<=19;i++)
    {
        uart_print("\r\n");
        uart_print("=============");
        uart_print("\r\n");
        char *obecne = rownania[i];
        float wynik = dodaj_odejmij(&obecne);
        char wynik_s[24];
        ftoa(wynik, wynik_s, 3);
        
        uart_print(rownania[i]);
        uart_print(" = ");
        uart_print(wynik_s);

    
    }
    
    }


    #define ilosc_komend 9

    uint8_t komendy[ilosc_komend] = {
        READ_DISP_ID,
        READ_DISP_ID4,
        READ_DISP_STATUS,
        READ_DISP_PWR_MD,
        READ_DISP_PX_FRMT,
        READ_DISP_IMG_FRMT,
        READ_DISP_SIG_MD,
        READ_SELF_DIAG,
        READ_MADCTL
    };

    uint8_t ID[ilosc_komend][4];

    char ID_S[8];

    uart_print("\r\n==konfiguracja==\r\n");

    for(uint8_t i = 0; i<ilosc_komend; i++)
    {
        ftoa(komendy[i], ID_S, 0);
        uart_print(ID_S);
        uart_print("\r\n");
        lcd_odczyt_komendy(komendy[i],ID[i]);

        ftoa(ID[i][0], ID_S, 0);
        uart_print(ID_S);
        uart_print(" ");

        ftoa(ID[i][1], ID_S, 0);
        uart_print(ID_S);
        uart_print(" ");

        ftoa(ID[i][2], ID_S, 0);
        uart_print(ID_S);
        
        uart_print("\r\n======\r\n");
    }


*/
