#include "progress.h"

#include <time.h>
#include <stdbool.h>
#include <stdio.h>

#include "options.h"
#include "protocol.h"

int progressOffset=0;
int progressFactor=1;

/* Empty unless initProgress() got a heading */
static char messageFormat[160];
static char doneText[160];
static bool        dialogDisplayed = false;
static struct timespec timeZero;
static struct timespec lastEmitTime;

static double elapsedSeconds(struct timespec *from, struct timespec *to) {
    return (to->tv_sec - from->tv_sec) + (to->tv_nsec - from->tv_nsec) / 1e9;
}

/* A heading such as "Analysing 3 files..." gives "... 2 remaining" while counting
 * down and "... Done." at the end. Without one the progress is a percentage. */
void initProgress(const char *heading) {
    if (heading != NULL) {
        snprintf(messageFormat, sizeof(messageFormat), "%s %%d remaining", heading);
        snprintf(doneText, sizeof(doneText), "%s Done.", heading);
    } else {
        messageFormat[0] = '\0';
        doneText[0] = '\0';
    }
    dialogDisplayed = false;
    clock_gettime(CLOCK_MONOTONIC, &timeZero);
    lastEmitTime = timeZero;
}

void writeProgressInformation(int value) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    const char *format = messageFormat[0] != '\0' ? messageFormat : "progress %d%%";

    if (options.progressUnthrottled) {
        dialogDisplayed = true;
    } else if (!dialogDisplayed) {
        if (elapsedSeconds(&timeZero, &now) <= 1.0)
            return;
        dialogDisplayed = true;
    } else {
        if (elapsedSeconds(&lastEmitTime, &now) < 0.2)
            return;
    }

    fprintf(stdout, "<%s>", PPC_PROGRESS);
    fprintf(stdout, format, value);
    fprintf(stdout, "</%s>\n", PPC_PROGRESS);
    fflush(stdout);
    lastEmitTime = now;
}

/* The last record, so the count-down does not stay behind. Never throttled, and
 * only if progress was shown at all. */
void finishProgress(void) {
    if (!dialogDisplayed || doneText[0] == '\0')
        return;
    fprintf(stdout, "<%s>%s</%s>\n", PPC_PROGRESS, doneText, PPC_PROGRESS);
    fflush(stdout);
}

void writeRelativeProgress(int progress) {
    if (progress == 0)
        initProgress(NULL);
    writeProgressInformation((100*progressOffset + progress)/progressFactor);
    if (progress==100)
        progressOffset++;
}
