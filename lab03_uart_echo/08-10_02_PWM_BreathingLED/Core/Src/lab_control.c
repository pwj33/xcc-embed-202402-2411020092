#include "lab_control.h"

static uint8_t LabControl_Elapsed(uint32_t now_ms,
                                  uint32_t start_ms,
                                  uint32_t interval_ms)
{
    return (uint8_t)((uint32_t)(now_ms - start_ms) >= interval_ms);
}

static LabMode LabControl_NextMode(LabMode mode)
{
    switch (mode)
    {
        case LAB_MODE_ON:
            return LAB_MODE_BLINK;
        case LAB_MODE_BLINK:
            return LAB_MODE_BREATH;
        case LAB_MODE_BREATH:
        default:
            return LAB_MODE_ON;
    }
}

void LabControl_Init(LabControl *control, uint32_t now_ms)
{
    control->breath_step = LAB_BREATH_STEP;
    control->key_state = LAB_KEY_IDLE;
    control->key_tick_ms = now_ms;
    LabControl_SelectMode(control, LAB_MODE_ON, now_ms);
}

void LabControl_SelectMode(LabControl *control, LabMode mode, uint32_t now_ms)
{
    control->mode = mode;
    control->blink_tick_ms = now_ms;
    control->breath_tick_ms = now_ms;

    switch (mode)
    {
        case LAB_MODE_BLINK:
            control->ccr = LAB_CCR_MAX;
            break;
        case LAB_MODE_BREATH:
            control->ccr = 0U;
            control->breath_step = LAB_BREATH_STEP;
            break;
        case LAB_MODE_ON:
        default:
            control->ccr = LAB_CCR_MAX;
            break;
    }
}

void LabControl_ForceNextMode(LabControl *control, uint32_t now_ms)
{
    LabControl_SelectMode(control,
                          LabControl_NextMode(control->mode),
                          now_ms);
}

uint16_t LabControl_Update(LabControl *control, uint32_t now_ms)
{
    switch (control->mode)
    {
        case LAB_MODE_BLINK:
            if (LabControl_Elapsed(now_ms,
                                   control->blink_tick_ms,
                                   LAB_BLINK_INTERVAL_MS))
            {
                control->blink_tick_ms = now_ms;
                control->ccr = (control->ccr == LAB_CCR_MAX) ?
                               0U : LAB_CCR_MAX;
            }
            break;

        case LAB_MODE_BREATH:
            if (LabControl_Elapsed(now_ms,
                                   control->breath_tick_ms,
                                   LAB_BREATH_UPDATE_INTERVAL_MS))
            {
                int32_t next_ccr;

                control->breath_tick_ms = now_ms;
                next_ccr = (int32_t)control->ccr + control->breath_step;

                if (next_ccr >= (int32_t)LAB_CCR_MAX)
                {
                    control->ccr = LAB_CCR_MAX;
                    control->breath_step = -LAB_BREATH_STEP;
                }
                else if (next_ccr <= 0)
                {
                    control->ccr = 0U;
                    control->breath_step = LAB_BREATH_STEP;
                }
                else
                {
                    control->ccr = (uint16_t)next_ccr;
                }
            }
            break;

        case LAB_MODE_ON:
        default:
            control->ccr = LAB_CCR_MAX;
            break;
    }

    return control->ccr;
}

uint16_t LabControl_GetCcr(const LabControl *control)
{
    return control->ccr;
}

uint8_t LabControl_ProcessButton(LabControl *control,
                                 uint8_t candidate_event,
                                 uint8_t pressed,
                                 uint32_t now_ms)
{
    switch (control->key_state)
    {
        case LAB_KEY_IDLE:
            if (candidate_event != 0U)
            {
                control->key_state = LAB_KEY_PRESS_DEBOUNCE;
                control->key_tick_ms = now_ms;
            }
            break;

        case LAB_KEY_PRESS_DEBOUNCE:
            if (pressed == 0U)
            {
                control->key_state = LAB_KEY_IDLE;
            }
            else if (LabControl_Elapsed(now_ms,
                                        control->key_tick_ms,
                                        LAB_BUTTON_DEBOUNCE_MS))
            {
                LabControl_ForceNextMode(control, now_ms);
                control->key_state = LAB_KEY_WAIT_RELEASE;
                return 1U;
            }
            break;

        case LAB_KEY_WAIT_RELEASE:
            if (pressed == 0U)
            {
                control->key_state = LAB_KEY_RELEASE_DEBOUNCE;
                control->key_tick_ms = now_ms;
            }
            break;

        case LAB_KEY_RELEASE_DEBOUNCE:
            if (pressed != 0U)
            {
                control->key_state = LAB_KEY_WAIT_RELEASE;
            }
            else if (LabControl_Elapsed(now_ms,
                                        control->key_tick_ms,
                                        LAB_BUTTON_DEBOUNCE_MS))
            {
                control->key_state = LAB_KEY_IDLE;
            }
            break;

        default:
            control->key_state = LAB_KEY_IDLE;
            break;
    }

    return 0U;
}
