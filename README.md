ofxSuperLog
===========
[![Build Status](https://travis-ci.org/armadillu/ofxSuperLog.svg?branch=master)](https://travis-ci.org/armadillu/ofxSuperLog)

This enhances the ofLog system to allow you to have one log call that simultaneously writes to a log file (with a timestamped name, per-launch) and to the screen.

To use, in ofApp::setup()

Call
	ofSetLoggerChannel(ofxSuperLog::getLogger(true, true, "logs"));

Where the first paramter is whether you want to write to the console, the second is whether you want to draw it to the screen, and the third, if you want to write to a file, what the folder is called.

If you specify a folder that doesn't exist it will create one for you.

There is some basic interaction with the screen based logging so you can minimize it. If you want to hide it completely you'd call this:

ofxSuperLog::getLogger()->setScreenLoggingEnabled(false);

Logging is handed off to a background thread through a bounded 4096-message
queue. Calls wait for space if the queue fills; accepted messages are drained
when the logger is destroyed. File and console output are therefore asynchronous.
The logger must remain alive until all logging threads have stopped. Output is
always serialized, so `setSyncronizedLogging` is retained as a compatibility
no-op. The screen history still uses a mutex to synchronize with drawing.

## Slug text rendering

For desktop OpenGL 3.3 or newer, add `ofxSlug` to your project and define
`USE_OFX_SLUG` in the project build settings so it applies to the addon sources.
Use C++20 or newer. Keep an `ofxSlug` instance as an app member and select a
loaded font after the OpenGL window is ready.

```cpp
#include "ofxSlug.h"
#include "ofxSuperLog.h"

// In setup(), with ofxSlug logFonts declared as an app member.
logFonts.setup();
if (logFonts.addFont("log", "fonts/SourceCodePro-Regular.ttf")) {
    ofxSuperLog::getLogger()->setFont(&logFonts, "log", 16.0f);
}
```

Press `+` or `-` while the log is expanded to resize it. To switch back to
bitmap text before releasing the Slug instance or font, call
`ofxSuperLog::getLogger()->setFont(nullptr, "")`.

The expanded panel batches the visible log rows together. Glyphs that use the
same atlas share a draw call, including module names and messages in different colors.
