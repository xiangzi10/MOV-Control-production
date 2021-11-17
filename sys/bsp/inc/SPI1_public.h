// SPI1_public.h

#ifndef SPI1_PUBLIC_H
#define SPI1_PUBLIC_H

/*
// Variables:
extern uint8_t spi1_active;
// extern uint8_t ocReqOutpDriverChipsUpdate;
*/

/*
union IOinBuf_t
{
  uint8_t ibBuf[4];
  uint32_t iwBuf;
};

extern union IOinBuf_t IOinBuf;
*/

/*
union IOoutBuf_t
{
  uint8_t obBuf[4];
  uint32_t owBuf;
};

extern union IOoutBuf_t IOoutBuf;
*/

//extern uint32_t DigOutBuf;
//extern uint32_t PrevDigOutBuf;

// Function prototypes:

void SPI1ClockDataToOutpDriverChips(uint8_t Data1, uint8_t Data2, uint8_t Data3);
uint8_t SPI1ReadDigitalInputs (uint8_t * readBuffer);
void DoAToDSpiTransfer( uint16_t *result_4f, uint8_t convReqCode );
void SPI1SendData (uint8_t *DataBuf, uint8_t NumBytes); 

#endif // SPI1_PUBLIC_H