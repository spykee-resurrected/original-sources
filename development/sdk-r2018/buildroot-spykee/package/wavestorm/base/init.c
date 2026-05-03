/////////////////////////////////////
//  Generated Initialization File  //
/////////////////////////////////////

#include "C8051F300.h"

// Peripheral specific initialization functions,
// Called from the Init_Device() function
void PCA_Init()
{
    PCA0MD    &= ~0x40;
    PCA0MD    = 0x00;
}

void Timer_Init()
{
    TCON      = 0x40;
    TMOD      = 0x20;
    CKCON     = 0x02;
    TH1       = 0xAD;
    TMR2CN    = 0x04;
    TMR2RLL   = 0xEA;
    TMR2RLH   = 0xFF;
}

void Port_IO_Init()
{
    // P0.0  -  Unassigned,  Push-Pull,  Digital
    // P0.1  -  Unassigned,  Push-Pull,  Digital
    // P0.2  -  Unassigned,  Push-Pull,  Digital
    // P0.3  -  Unassigned,  Push-Pull,  Digital
    // P0.4  -  Unassigned,  Push-Pull,  Digital
    // P0.5  -  Unassigned,  Open-Drain, Digital
    // P0.6  -  Unassigned,  Open-Drain, Digital
    // P0.7  -  Unassigned,  Open-Drain, Digital

    P0MDOUT   = 0x1F;
    XBR2      = 0x40;
}

void Oscillator_Init()
{
    OSCICN    = 0x07;
}

void Interrupts_Init()
{
    IP        = 0x20;
    IE        = 0xA8;
}

// Initialization function for device,
// Call Init_Device() from your main program
void Init_Device(void)
{
    PCA_Init();
    Timer_Init();
    Port_IO_Init();
    Oscillator_Init();
    Interrupts_Init();
}
