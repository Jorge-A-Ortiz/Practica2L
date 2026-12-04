#ifndef SONARSTEP_MANUAL_ANGLE_H
#define SONARSTEP_MANUAL_ANGLE_H

/* Discard an unconfirmed angle when leaving MANUAL. */
void ManualAngle_Cancel(void);

/* Handle one debounced key event in MANUAL mode, from the main loop. */
void ManualAngle_HandleKey(char key);

#endif /* SONARSTEP_MANUAL_ANGLE_H */
