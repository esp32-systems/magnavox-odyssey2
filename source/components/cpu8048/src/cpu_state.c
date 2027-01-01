// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpu_state.c
//      Purpose :   Intel 8048 CPU emulation : its state.
//      Date :      1st January 2027
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//

#include "cpu_module.h"

CPU8048STATE cpu8048 = { .breakAddress = { -1,-1 } };

/**
 * @brief      Set the interrupt request line. It stays as it is until changed.
 *
 * @param      asserted  true if a device is interrupting
 */
void CPUSetINT(bool asserted) { cpu8048.intLine = asserted; }
