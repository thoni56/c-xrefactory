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
static ProgressSink *progressSink = NULL;

static void writeProgressRecord(const char *text) {
    fprintf(stdout, "<%s>%s</%s>\n", PPC_PROGRESS, text, PPC_PROGRESS);
    fflush(stdout);
}

ProgressSink serverProgressSink = {
    .started = writeProgressRecord,
    .reported = writeProgressRecord,
    .finished = writeProgressRecord,
};

void setProgressSink(ProgressSink *sink) {
    progressSink = sink;
}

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
    if (progressSink == NULL)
        return;

    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    bool first = !dialogDisplayed;
    if (!options.progressUnthrottled) {
        if (first && elapsedSeconds(&timeZero, &now) <= 1.0)
            return;
        if (!first && elapsedSeconds(&lastEmitTime, &now) < 0.2)
            return;
    }
    dialogDisplayed = true;

    const char *format = messageFormat[0] != '\0' ? messageFormat : "progress %d%%";
    char text[200];
    snprintf(text, sizeof(text), format, value);
    if (first)
        progressSink->started(text);
    else
        progressSink->reported(text);
    lastEmitTime = now;
}

/* The last record, so the count-down does not stay behind. Never throttled, and
 * only if progress was shown at all. */
void finishProgress(void) {
    if (progressSink == NULL || !dialogDisplayed || doneText[0] == '\0')
        return;
    progressSink->finished(doneText);
}

void writeRelativeProgress(int progress) {
    if (progress == 0)
        initProgress(NULL);
    writeProgressInformation((100*progressOffset + progress)/progressFactor);
    if (progress==100)
        progressOffset++;
}
