// Resets the Teensy if loop() stops, so that a freeze recovers by itself.
//
// The core switches the watchdog off at start-up but leaves it open to being
// set up later. Starting it only once setup() has finished means the start-up
// pause can never turn into a reset loop. It stops while the processor is
// halted for debugging, which is how the bootloader takes over for an upload.
#pragma once

#define WATCHDOG_MS (8 * 1000UL) // far longer than any frame

#if defined(KINETISK)

inline void watchdogStart() {
  noInterrupts(); // the unlocked window is only a few hundred clock cycles
  WDOG_UNLOCK = WDOG_UNLOCK_SEQ1;
  WDOG_UNLOCK = WDOG_UNLOCK_SEQ2;
  __asm__ volatile ("nop");
  __asm__ volatile ("nop");
  WDOG_TOVALH = WATCHDOG_MS >> 16; // counted by the 1kHz low power oscillator
  WDOG_TOVALL = WATCHDOG_MS & 0xFFFF;
  WDOG_PRESC = 0;
  WDOG_STCTRLH = WDOG_STCTRLH_ALLOWUPDATE | WDOG_STCTRLH_WDOGEN
               | WDOG_STCTRLH_WAITEN | WDOG_STCTRLH_STOPEN;
  interrupts();
}

inline void watchdogFeed() {
  static unsigned long last = 0;
  if (millis() - last < 100) return; // refreshing very rapidly is not allowed
  last = millis();
  noInterrupts();
  WDOG_REFRESH = 0xA602;
  WDOG_REFRESH = 0xB480;
  interrupts();
}

// Whether the last reset was the watchdog's doing
inline bool watchdogFired() { return RCM_SRS0 & RCM_SRS0_WDOG; }

// Freeze on purpose, to prove the watchdog works
inline void watchdogTest() { for (;;) {} }

#else // the emulator, which provides its own

void watchdogStart();
void watchdogFeed();
bool watchdogFired();
void watchdogTest();

#endif
