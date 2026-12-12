#include "pico/stdlib.h"
#include "haptic_motor.hpp"

int main() {
    stdio_init_all();

    gb::drivers::HapticMotor motor(0);
    motor.init();

    while (true) {
        motor.setPower(100); 
        sleep_ms(500);      

        motor.stop();       
        sleep_ms(1000);     
    }

    return 0;
}
