#ifndef PROGRESS_H
#define PROGRESS_H

#include <stdint.h>

/* One stage of a long job. The weights of all stages should add up to 100. */
typedef struct
{
    const char *name;
    uint8_t     weight;
} Progress_Stage_t;

/* Called only when the overall percentage increases. */
typedef void (*Progress_Sink_t)(uint8_t percent, const char *stage, void *context);

void Progress_Start(const Progress_Stage_t *stages, uint8_t count,
                    Progress_Sink_t sink, void *context);

/* done/total of the given stage (index into the stages table). total < 2^24. */
void Progress_Update(uint8_t stage, uint32_t done, uint32_t total);

/* Report 100 % (call only after the job succeeded). */
void Progress_Finish(void);

#endif /* PROGRESS_H */