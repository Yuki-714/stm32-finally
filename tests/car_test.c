#include <assert.h>
#include <stdio.h>
#include "Car.h"
#include "Motor.h"

static int16_t motors[4];
static void capture(unsigned id, uint8_t direction, uint16_t speed)
{
    assert(speed <= 1000);
    assert(direction == MOTOR_FORWARD || direction == MOTOR_REVERSE);
    motors[id] = (int16_t)(direction == MOTOR_FORWARD ? speed : -(int)speed);
}
void Motor1_SetSpeed(uint8_t d, uint16_t s) { capture(0, d, s); }
void Motor2_SetSpeed(uint8_t d, uint16_t s) { capture(1, d, s); }
void Motor3_SetSpeed(uint8_t d, uint16_t s) { capture(2, d, s); }
void Motor4_SetSpeed(uint8_t d, uint16_t s) { capture(3, d, s); }
static void expect(int a, int b, int c, int d)
{ assert(motors[0] == a && motors[1] == b && motors[2] == c && motors[3] == d); }
int main(void)
{
    Car_SetMotorSpeeds(400, -400, 400, -400); expect(400, -400, 400, -400);
    Car_SetMotorSpeeds(INT16_MIN, INT16_MAX, -1, 0); expect(-1000, 1000, -1, 0);
    Car_Stop(); expect(0, 0, 0, 0);
    Car_SetSpeed(-400, 500); expect(-400, 500, 500, -400);
    Car_SetSpeed(INT16_MAX, INT16_MIN); expect(1000, -1000, -1000, 1000);
    Car_Forward(400); expect(400, 400, 400, 400);
    Car_TrackLeftSmall(); expect(220, 500, 500, 220);
    Car_TrackLeftLarge(); expect(0, 550, 550, 0);
    Car_TrackRightSmall(); expect(500, 220, 220, 500);
    Car_TrackRightLarge(); expect(550, 0, 0, 550);
    puts("PASS: signed independent motor speeds, limits, existing side/track mappings");
    return 0;
}
