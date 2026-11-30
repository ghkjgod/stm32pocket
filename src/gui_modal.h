#ifndef GUI_MODAL_H
#define GUI_MODAL_H

#include <stdint.h>

typedef struct {
    const char *title;
    const char *lines[3];
    uint8_t line_count;
} GuiModalContent_t;

void GUI_ModalRender(const GuiModalContent_t *content);

#endif
