/**     ___           ___           ___                         ___           ___
 *     /__/\         /  /\         /  /\         _____         /  /\         /__/|
 *    |  |::\       /  /::\       /  /::|       /  /::\       /  /::\       |  |:|
 *    |  |:|:\     /  /:/\:\     /  /:/:|      /  /:/\:\     /  /:/\:\      |  |:|
 *  __|__|:|\:\   /  /:/~/::\   /  /:/|:|__   /  /:/~/::\   /  /:/  \:\   __|__|:|
 * /__/::::| \:\ /__/:/ /:/\:\ /__/:/ |:| /\ /__/:/ /:/\:| /__/:/ \__\:\ /__/::::\____
 * \  \:\~~\__\/ \  \:\/:/__\/ \__\/  |:|/:/ \  \:\/:/~/:/ \  \:\ /  /:/    ~\~~\::::/
 *  \  \:\        \  \::/          |  |:/:/   \  \::/ /:/   \  \:\  /:/      |~~|:|~~
 *   \  \:\        \  \:\          |  |::/     \  \:\/:/     \  \:\/:/       |  |:|
 *    \  \:\        \  \:\         |  |:/       \  \::/       \  \::/        |  |:|
 *     \__\/         \__\/         |__|/         \__\/         \__\/         |__|/
 *
 *  Description:
 *				 make your ofLog display on the screen and optionally to a file and the console.
 *
 *  Usage:
 *				To enable: in ofApp::setup()
 *				Do this:
 *					ofSetLoggerChannel(ofxSuperLog::getLogger(true, true, "logs"));
 *
 *				And it will log your logs to a file with a timestamp in logs/ and log to the screen.
 *
 *				To turn off screen logging temporarily:
 *				ofxSuperLog::getLogger().setScreenLoggingEnabled(false);
 *
 *  ofxSuperLog.h, created by Marek Bereza on 02/09/2013.
 */



#include "ofMain.h"
#include <atomic>
#include <ctime>
#include <memory>
#include <thread>

#if defined(__has_include) /*llvm only - query about header files being available or not*/
	#if __has_include("ofxFontStash.h") && !defined(DISABLE_AUTO_FIND_FONSTASH_HEADERS)
		#ifndef USE_OFX_FONTSTASH
			#define USE_OFX_FONTSTASH
		#endif
	#endif
#endif

#include "ofxSuperLogDisplay.h"

#if defined(TARGET_OSX) || defined(TARGET_LINUX)
#include <cxxabi.h>
#endif

#ifdef USE_OFX_FONTSTASH
	class ofxFontStash;
#endif

#define SUPERLOG_TYPE_NAME							demangled_type_info_name(typeid(this))
#define SUPERLOG_TYPE_NAME_WITH_FUNC				(demangled_type_info_name(typeid(this)) + "::" + string(__func__) + "()")
#define SUPERLOG_TYPE_NAME_WITH_FUNC_AND_LINE		(demangled_type_info_name(typeid(this)) + "::" + string(__func__) + "():" + ofToString(__LINE__))

#pragma once


class ofxSuperLog: public ofBaseLoggerChannel {

public:

	static ofPtr<ofxSuperLog> &getLogger(bool writeToConsole = true, bool drawToScreen = true, string logDirectory = "");

	// this affects the display only,  sets how many lines the scroll will have.
	void setMaxNumLogLines(int maxNumLogLines);

	void setScreenLoggingEnabled(bool enabled);
	bool isScreenLoggingEnabled();

	void setMaximized(bool maximized);

	// Retained for compatibility; output is always serialized by the consumer.
	void setSyncronizedLogging(bool useMutex);

	#ifdef USE_OFX_FONTSTASH
	void setFont(ofxFontStash * font, float fontSiz);
	#endif
	#ifdef USE_OFX_SLUG
	// Use a loaded font from the renderer, which must outlive its use by the logger.
	// Pass nullptr to return to the bitmap font.
	bool setFont(ofxSlug* renderer, const std::string& fontID, float size = 16.0f);
	#endif

	void setUseScreenColors(bool u){ displayLogger.setUseColors(u); }
	void setColorForLogLevel(ofLogLevel l, const ofColor &c){ displayLogger.setColorForLogLevel(l, c); }
	void setAutoDraw(bool autoDraw){displayLogger.setAutoDraw(autoDraw);}
	void setColorTerm(bool color) { colorTerm = color;}

	///this defines how much space the on-screen logging will take when the log is visible
	///the panel is always on the right side. You must supply a % [0..1] of how much of the
	///whole screen the panel takes.
	void setDisplayWidth( float widthPercent){displayLogger.setPanelWidth(widthPercent);}

	void log(ofLogLevel level, const string & module, const string & message);

	void log(ofLogLevel logLevel, const string & module, const char* format, ...);

	void log(ofLogLevel logLevel, const string & module, const char* format, va_list args);

	virtual ~ofxSuperLog();

	void draw(float w, float h);

	static void clearOldLogs(string path, int numDays);
    
    ofxSuperLogDisplay& getDisplayLogger(){return displayLogger;}
	
	void setFileLogShowsTimestamps(bool t){fileLogShowsTimestamps = t;}
	
	string getCurrentLogFile(){return currentLogFile;}

	void setConsoleShouldShowTimestamps(bool c){consoleShowTimestamps = c;}

	// Call at setup
	void setWindowsEventLogging(bool _bEnabled, string _logName = "ofApp");

private:

	static ofPtr<ofxSuperLog> logger;
	static ofxSuperLog *logPtr;
	ofxSuperLog(bool writeToConsole, bool drawToScreen, string logDirectory);

    string logDirectory;

	bool loggingToFile;
	bool loggingToScreen;
	bool loggingToConsole;
	ofConsoleLoggerChannel consoleLogger;
	ofFileLoggerChannel fileLogger;
	ofxSuperLogDisplay displayLogger;

	std::atomic<bool> fileLogShowsTimestamps{true};
	std::atomic<bool> consoleShowTimestamps{false};
	
	string currentLogFile;
	
	string filterModuleName(const string &);
	size_t maxModuleLen = 8; //len of the longest OF log module
	std::atomic<bool> colorTerm{false};
	
	struct LogEntry {
		ofLogLevel level;
		string module;
		string message;
		std::time_t timestamp = 0;
		bool fileTimestamp = false;
		bool consoleTimestamp = false;
		bool color = false;
	};
	struct QueueSlot {
		std::atomic<std::size_t> sequence;
		LogEntry entry;
	};
	static const std::size_t queueCapacity = 4096;
	std::unique_ptr<QueueSlot[]> queue;
	std::atomic<std::size_t> enqueuePos{0};
	std::atomic<std::size_t> dequeuePos{0};
	std::atomic<bool> running{true};
	std::thread worker;
	bool tryEnqueue(LogEntry &entry);
	bool tryDequeue(LogEntry &entry);
	void enqueue(ofLogLevel level, string module, string message);
	void consume();
	void writeEntry(const LogEntry &entry);

	string getEmojiForLogLevel(ofLogLevel level);

	bool bWindowsEventLoggingEnabled = false;
	string windowsEventLoggingName = "ofApp"; // Should be the name of this app
};

std::string demangled_type_info_name(const std::type_info&ti);
