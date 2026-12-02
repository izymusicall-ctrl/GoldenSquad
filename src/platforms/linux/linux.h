#ifndef GOLDENSQUAD_LINUXOS_H
#define GOLDENSQUAD_LINUXOS_H

#include <stdbool.h>

typedef struct {
  int x;
  int y;
  int width;
  int height;
} LinuxWorkArea;

bool linux_get_work_area(LinuxWorkArea *area);

#endif
