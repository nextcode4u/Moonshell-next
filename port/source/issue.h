#pragma once
typedef enum {
    ISSUE_NONE,
#define ISSUE(id, ...) ISSUE_##id,
#include "issues.inc"
#undef ISSUE
    ISSUE_COUNT
} MediaIssue;
