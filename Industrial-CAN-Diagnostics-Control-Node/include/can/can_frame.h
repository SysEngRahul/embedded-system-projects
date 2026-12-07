/**
 * @file can_frame.h
 * @brief Hardware-independent representation of a CAN 2.0A/B data frame.
 */
#ifndef CAN_FRAME_H
#define CAN_FRAME_H

#include <stdint.h>
#include <stdbool.h>

#define CAN_MAX_DLC 8

typedef struct {
    uint32_t id;                 /**< 11-bit standard or 29-bit extended ID */
    bool     extended;           /**< true = 29-bit ID, false = 11-bit ID   */
    bool     rtr;                /**< remote transmission request frame    */
    uint8_t  dlc;                /**< data length, 0..8                    */
    uint8_t  data[CAN_MAX_DLC];
} can_frame_t;

/** Zero-initialise a frame and set its identifier fields. */
static inline void can_frame_init(can_frame_t *f, uint32_t id, bool extended)
{
    f->id = id;
    f->extended = extended;
    f->rtr = false;
    f->dlc = 0;
    for (int i = 0; i < CAN_MAX_DLC; i++) {
        f->data[i] = 0;
    }
}

#endif /* CAN_FRAME_H */
