#ifndef PROGRESS_H_INCLUDED
#define PROGRESS_H_INCLUDED

/* Where the progress goes: the first record that is shown, the ones after it, and the
 * last one, "... Done." */
typedef struct {
    void (*started)(const char *text);
    void (*reported)(const char *text);
    void (*finished)(const char *text);
} ProgressSink;

/* The <progress> records of the server protocol */
extern ProgressSink serverProgressSink;

extern int progressFactor;
extern int progressOffset;

/* Without a sink no progress is sent */
extern void setProgressSink(ProgressSink *sink);
extern void initProgress(const char *heading);
extern void writeProgressInformation(int value);
extern void writeRelativeProgress(int progress);
extern void finishProgress(void);

#endif
