#ifndef FUMAN_CPU_ERROR_H
#define FUMAN_CPU_ERROR_H
enum cpu_fault_action { CPU_FAULT_ABORT };
unsigned cpu_fault_choice(unsigned vector, unsigned sr, unsigned pc);
#endif
