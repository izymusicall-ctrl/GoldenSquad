#include "folder_picker.h"
#include <string.h>

typedef struct
{
    FdsThread thread;
    bool active;
    s32 result; // PickResult, written by the picker thread
    char start[PATH_CAP];
    char chosen[PATH_CAP];
} FolderPicker;

static FolderPicker picker;

static s32 picker_thread(void *arg)
{
    FolderPicker *p = arg;
    PickResult result = platform_pick_folder(p->start, p->chosen, sizeof(p->chosen));
    fds_atomic_store_s32(&p->result, (s32)result);
    return 0;
}

bool folder_picker_begin(FdsPath *start)
{
    FDS_ASSERT(start, "Invalid arguments to folder_picker_begin()");
    if (picker.active)
        return true;
    char *path = fds_path_format(start, FDS_PATH_NATIVE);
    snprintf(picker.start, sizeof(picker.start), "%s", path);
    fds_free(path);
    picker.chosen[0] = '\0';
    fds_atomic_store_s32(&picker.result, PICK_RUNNING);
    if (!fds_thread_create(&picker.thread, picker_thread, &picker))
    {
        fds_log(FERROR, "Could not start the folder dialog thread");
        return false;
    }
    picker.active = true;
    return true;
}

PickResult folder_picker_poll(char *out, usize cap)
{
    FDS_ASSERT(out && cap > 0, "Invalid arguments to folder_picker_poll()");
    if (!picker.active)
        return PICK_IDLE;

    PickResult result = (PickResult)fds_atomic_load_s32(&picker.result);
    if (result == PICK_RUNNING)
        return PICK_RUNNING;

    fds_thread_join(&picker.thread, NULL);
    picker.active = false;
    if (result == PICK_CHOSEN)
        snprintf(out, cap, "%s", picker.chosen);
    return result;
}

void folder_picker_shutdown(void)
{
    if (picker.active)
        fds_thread_detach(&picker.thread);
    picker.active = false;
}
