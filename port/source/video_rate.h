#pragma once

// Only the input rate is capped. The audio clock selects the latest due
// picture on each refresh. Faster sources may need automatic frame skipping.
enum { VIDEO_INPUT_FPS = 60, VIDEO_GUIDE_FPS = 15 };
