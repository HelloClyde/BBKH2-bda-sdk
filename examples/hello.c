#include "h2_sdk.h"

enum { DETAILS = 100, CHECK_SD, STATUS };

const char *device_summary(void);

static void show_status(H2Window dialog, const char *text)
{
    const H2Gui *gui = h2_gui();
    H2Window label = gui->get_dialog_item(dialog, STATUS);
    if (label && label != H2_INVALID_WINDOW)
        gui->send_message(label, H2_MSG_SETTEXT, 0, (uintptr_t)text);
}

static int dialog_proc(H2Window dialog, uint32_t message, uintptr_t wparam, uintptr_t lparam)
{
    const H2Gui *gui = h2_gui();
    if (message == H2_MSG_INITDIALOG) {
        show_status(dialog, device_summary());
        return 1;
    }
    if (message == H2_MSG_CLOSE ||
        (message == H2_MSG_COMMAND && h2_command_id(wparam) == H2_IDCANCEL)) {
        gui->end_dialog(dialog, H2_IDCANCEL);
        return 0;
    }
    if (message == H2_MSG_COMMAND) {
        switch (h2_command_id(wparam)) {
        case DETAILS:
            h2_message_box(dialog, device_summary(), "固件信息", H2_MB_OK);
            return 0;
        case CHECK_SD:
            show_status(dialog, h2_files()->sd_present() ? "已插入 SD 卡（C 盘）" : "未插入 SD 卡");
            return 0;
        }
    }
    return gui->default_dialog_proc(dialog, message, wparam, lparam);
}

static const H2Control controls[] = {
    { "static", H2_WS_VISIBLE, 18, 22, 390, 30, STATUS, "", 0, 0 },
    { "button", H2_WS_VISIBLE | H2_WS_TABSTOP, 18, 88, 114, 32, DETAILS, "固件信息", 0, 0 },
    { "button", H2_WS_VISIBLE | H2_WS_TABSTOP, 140, 88, 114, 32, CHECK_SD, "检测 SD 卡", 0, 0 },
    { "button", H2_WS_VISIBLE | H2_WS_TABSTOP, 262, 88, 114, 32, H2_IDCANCEL, "返回", 0, 0 },
};

int h2_main(void)
{
    H2Dialog dialog = {
        .style = H2_WS_CAPTION | H2_WS_DLGFRAME | H2_WS_BORDER,
        .x = 30, .y = 50, .width = 420, .height = 172,
        .caption = "H2 SDK 示例",
        .control_count = sizeof(controls) / sizeof(controls[0]),
        .controls = controls,
    };
    return h2_gui()->dialog_box(&dialog, H2_DESKTOP, dialog_proc, 0);
}
