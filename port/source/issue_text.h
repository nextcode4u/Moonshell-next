#pragma once
#include "issue.h"
#include "labels.h"
#include <stdio.h>

// One browser notice at a time. Decode errors survive closing the file.
static const char *issue_text(MediaIssue id, unsigned language)
{
    static const struct {
        const char *message, *hint;
        Label label;
    } issues[ISSUE_COUNT] = {
#define ISSUE(key, text, hint, label) [ISSUE_##key] = {text, hint, label},
#include "issues.inc"
#undef ISSUE
    };
    static char line[96];
    if ((unsigned)id >= ISSUE_COUNT || id == ISSUE_NONE)
        return NULL;
    if (!language)
        return issues[id].message;
    const char *label = translated(language, issues[id].label);
    if (!*issues[id].hint)
        return label;
    snprintf(line, sizeof line, "%s / %s", issues[id].hint, label);
    return line;
}
