#include "gui_modal.h"

#include "gui.h"

void GUI_ModalRender(const GuiModalContent_t *content)
{
    uint8_t index;

    GUI_DrawRect(1u, 1u, 126u, 62u, true);
    GUI_DrawString(8u, 5u, content->title);
    GUI_DrawLine(3, 14, 124, 14, true);
    for (index = 0u; index < content->line_count; ++index) {
        GUI_DrawString(5u, (uint8_t)(19u + (index * 10u)),
                       content->lines[index]);
    }
    GUI_DrawLine(3, 49, 124, 49, true);
    GUI_DrawString(5u, 53u, "OK:CONF BACK:CANCEL");
}
