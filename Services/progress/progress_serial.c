#include "progress_serial.h"
#include "logger/frontend/logger.h"
#include "timecore/timecore.h"

void ProgressSink_Serial(uint8_t percent, const char *stage, void *context)
{
    char bar[21];
    uint8_t filled = (uint8_t)(percent / 5U);       /* 20 cells */

    (void)context;

    for (uint8_t i = 0U; i < 20U; i++)
    {
        bar[i] = (i < filled) ? '#' : '-';
    }
    bar[20] = '\0';

    /* The main loop is blocked during programming, so advance the log
     * timestamp here. */
    LOG_MainLoop(TimeCore_GetTick());

    LOG_INFO(LOG_MODULE_SYSTEM, "%s [%s] %u%%", stage, bar, (unsigned int)percent);
}