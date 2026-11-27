#ifndef USER_REMOTE_CONFIG_H
#define USER_REMOTE_CONFIG_H

/* Course experiment 2, Fig. 2.10: 1 rear-left, 2 rear-right,
 * 3 front-right, 4 front-left. Change only if the actual wiring differs.
 * These mappings affect wireless remote control only. */
#define REMOTE_REAR_LEFT_MOTOR    1
#define REMOTE_REAR_RIGHT_MOTOR   2
#define REMOTE_FRONT_RIGHT_MOTOR  3
#define REMOTE_FRONT_LEFT_MOTOR   4
#define REMOTE_STRAFE_SIGN        1

/* Same 0..1000 PWM scale as the existing motor driver. */
#define REMOTE_MOVE_PWM           400
#define REMOTE_TURN_PWM           400

/* Repeat the desired movement command every 200 ms for continuous motion.
 * Silence, disconnect or a non-motion character stops the car. */
#define REMOTE_COMMAND_TIMEOUT_MS 1000u

#endif
