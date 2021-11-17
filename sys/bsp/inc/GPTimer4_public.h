// GPTimer4_public.h

#ifndef GP_TIMER4_PUBLIC_H
#define GP_TIMER4_PUBLIC_H

void InitSpeakerParms(void);

// This routine is used by Task_Parse to turn on/off the Audio PWM generation.
void TurnAudio(uint8_t audioswitch);

#define PWM_OFF     0
#define PWM_ON      !PWM_OFF

void SetAudioFrequency(uint16_t frequency);
void SetAudioDutyCycle(uint16_t dutycycle);
void SetAudioParameters(uint16_t Afrequency, uint8_t Adutycycle, uint8_t requestedVolume);

#endif // GP_TIMER4_PUBLIC_H