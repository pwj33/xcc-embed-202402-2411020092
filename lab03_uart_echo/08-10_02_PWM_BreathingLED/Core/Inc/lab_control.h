#ifndef LAB_CONTROL_H
#define LAB_CONTROL_H

#include <stdint.h>

#define LAB_CCR_MAX                    800U
#define LAB_BLINK_INTERVAL_MS          500U
#define LAB_BUTTON_DEBOUNCE_MS         20U

#define LAB_BREATH_PROFILE_2S          0
#define LAB_BREATH_PROFILE_4S          1

/* Change this one value to reproduce the 2 s or 4 s breathing build. */
#ifndef LAB_BREATH_PROFILE
#define LAB_BREATH_PROFILE             LAB_BREATH_PROFILE_4S
#endif

#if LAB_BREATH_PROFILE == LAB_BREATH_PROFILE_2S
#define LAB_BREATH_UPDATE_INTERVAL_MS  5U
#elif LAB_BREATH_PROFILE == LAB_BREATH_PROFILE_4S
#define LAB_BREATH_UPDATE_INTERVAL_MS  10U
#else
#error "LAB_BREATH_PROFILE must select the 2 s or 4 s profile"
#endif

#define LAB_BREATH_STEP                4

/* Set to 1 and choose a value for the fixed-duty task. */
#define LAB_FIXED_DUTY_TEST            1
#define LAB_FIXED_DUTY_CCR             800U

typedef enum
{
    LAB_MODE_ON = 0,
    LAB_MODE_BLINK,
    LAB_MODE_BREATH
} LabMode;

typedef enum
{
    LAB_KEY_IDLE = 0,
    LAB_KEY_PRESS_DEBOUNCE,
    LAB_KEY_WAIT_RELEASE,
    LAB_KEY_RELEASE_DEBOUNCE
} LabKeyState;

typedef struct
{
    LabMode mode;
    uint16_t ccr;
    int16_t breath_step;
    uint32_t blink_tick_ms;
    uint32_t breath_tick_ms;
    LabKeyState key_state;
    uint32_t key_tick_ms;
} LabControl;

void LabControl_Init(LabControl *control, uint32_t now_ms);
void LabControl_SelectMode(LabControl *control, LabMode mode, uint32_t now_ms);
void LabControl_ForceNextMode(LabControl *control, uint32_t now_ms);
uint16_t LabControl_Update(LabControl *control, uint32_t now_ms);
uint16_t LabControl_GetCcr(const LabControl *control);
uint8_t LabControl_ProcessButton(LabControl *control,
                                 uint8_t candidate_event,
                                 uint8_t pressed,
                                 uint32_t now_ms);

#endif
