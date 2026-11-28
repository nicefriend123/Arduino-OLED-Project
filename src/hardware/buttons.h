
#pragma once
#include <Arduino.h>

struct ButtonEvents {
    bool sw1;
    bool sw2;
    bool sw3;
    bool any;
};

void initButtons();
ButtonEvents pollButtons();
