#ifndef SWD_PROGRAM_TEST_H
#define SWD_PROGRAM_TEST_H

void SWD_TestProgramImage(void);

/* DESTRUCTIVE STM32F401RCT6 package program/verify test; leaves target halted. */
void SWD_FlashTestImageF4(void);

#endif /* SWD_PROGRAM_TEST_H */