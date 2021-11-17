// DeafSupport_public.h

#ifndef DEAF_SUPPORT_PUBLIC_H
#define DEAF_SUPPORT_PUBLIC_H

#define STROBE_LIGHT_OFF	0
#define STROBE_LIGHT_ON		1

// Deaf support
void ToggleStrobeLight (uint8_t strobeLightRequest);
void InitStrobeLight (void); /*(uint8_t strobeLightRequest);*/

#endif // DEAF_SUPPORT_PUBLIC_H