// SafetyCircuit_public.h

#ifndef SAFETYCIRCUIT_PUBLIC_H
#define SAFETYCIRCUIT_PUBLIC_H

#define LEFT_SAFETY_CIRCUIT 1
#define RIGHT_SAFETY_CIRCUIT 2

#define SC_NORMAL			0
#define SC_TRIPPED		1

// Function prototypes:
uint8_t GetSafetyCircuitStatus (uint8_t side);
void initSafetyCircuits (void);

#endif // SAFETYCIRCUIT_PUBLIC_H