/////////////////////////////////////
//  Generated Initialization File  //
/////////////////////////////////////

#include "C8051F330.h"

// Peripheral specific initialization functions,
// Called from the Init_Device() function
void PCA_Init()
{
    PCA0CN    = 0x40;
    PCA0MD    &= ~0x40;
    PCA0MD    = 0x01;
    PCA0CPM2  = 0x49;
}

void Timer_Init()
{
    TCON      = 0x51;
    TMOD      = 0x21;
    CKCON     = 0x01;
    TL1       = 0x32;
    TH1       = 0xB0;
}

void UART_Init()
{
    SCON0     = 0x10;
}

void ADC_Init()
{
    AMX0P     = 0x0A;
    AMX0N     = 0x11;
    ADC0CN    = 0xC0;
    ADC0GTH   = 0x00;
    ADC0GTL   = 0x40;
}

void Voltage_Reference_Init()
{
    REF0CN    = 0x0E;
}

void Port_IO_Init()
{
    // P0.0  -  Skipped,     Push-Pull,  Digital
    // P0.1  -  CEX0 (PCA),  Push-Pull,  Digital
    // P0.2  -  Skipped,     Push-Pull,  Digital
    // P0.3  -  CEX1 (PCA),  Push-Pull,  Digital
    // P0.4  -  TX0 (UART0), Open-Drain, Digital
    // P0.5  -  RX0 (UART0), Open-Drain, Digital
    // P0.6  -  Skipped,     Open-Drain, Digital
    // P0.7  -  Skipped,     Open-Drain, Digital

    // P1.0  -  Skipped,     Open-Drain, Analog
    // P1.1  -  Skipped,     Open-Drain, Analog
    // P1.2  -  Skipped,     Open-Drain, Analog
    // P1.3  -  CEX2 (PCA),  Open-Drain, Digital
    // P1.4  -  Unassigned,  Open-Drain, Digital
    // P1.5  -  Unassigned,  Open-Drain, Digital
    // P1.6  -  Unassigned,  Open-Drain, Digital
    // P1.7  -  Unassigned,  Push-Pull,  Digital

    P1MDIN    = 0xF8;
    P0MDOUT   = 0x0F;
    P1MDOUT   = 0x80;
    P0SKIP    = 0xC5;
    P1SKIP    = 0x07;
    XBR0      = 0x01;
    XBR1      = 0xC3;
}

void Oscillator_Init()
{
    OSCICN    = 0x83;
}

void Interrupts_Init()
{
    IE        = 0x91;
    EIE1      = 0x18;
    EIP1      = 0x04;
    IT01CF    = 0x76;
}

// Initialization function for device,
// Call Init_Device() from your main program
void Init_Device(void)
{
    PCA_Init();
    Timer_Init();
    UART_Init();
    ADC_Init();
    Voltage_Reference_Init();
    Port_IO_Init();
    Oscillator_Init();
    Interrupts_Init();
}
