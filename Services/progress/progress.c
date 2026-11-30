#include <stddef.h>
#include <stdbool.h>

#include "progress.h"

static const Progress_Stage_t *s_stages;
static uint8_t                 s_count;
static Progress_Sink_t         s_sink;
static void                   *s_context;
static uint8_t                 s_last_percent;
static bool                    s_active;


void Progress_Start(const Progress_Stage_t *stages, uint8_t count,
                    Progress_Sink_t sink, void *context)
{
    s_stages       = stages;
    s_count        = count;
    s_sink         = sink;
    s_context      = context;
    s_last_percent = 0U;
    s_active       = (stages != NULL) && (count > 0U) && (sink != NULL);

    if (s_active)
    {
        s_sink(0U, s_stages[0].name, s_context);
    }
}


void Progress_Update(uint8_t stage, uint32_t done, uint32_t total)
{
    uint32_t percent = 0U;

    if (!s_active || (stage >= s_count)) { return; }

    for (uint8_t i = 0U; i < stage; i++)
    {
        percent += s_stages[i].weight;
    }

    if (total != 0U)
    {
        if (done > total) { done = total; }
        percent += ((uint32_t)s_stages[stage].weight * done) / total;
    }

    if (percent > 100U) { percent = 100U; }

    if ((uint8_t)percent > s_last_percent)
    {
        s_last_percent = (uint8_t)percent;
        s_sink(s_last_percent, s_stages[stage].name, s_context);
    }
}


void Progress_Finish(void)
{
    if (s_active && (s_last_percent < 100U))
    {
        s_last_percent = 100U;
        s_sink(100U, s_stages[s_count - 1U].name, s_context);
    }
}