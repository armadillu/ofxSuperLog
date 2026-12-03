/**
 *  ofxSuperLogDisplayLoggerChannel.cpp
 *
 *  Created by Marek Bereza on 02/09/2013.
 */

#include "ofxSuperLogDisplay.h"
#ifdef USE_OFX_FONTSTASH
	#include "ofxFontStash.h"
#endif
#ifdef USE_OFX_SLUG
	#include "ofxSlug.h"
#endif

#include <cstdarg>
#include <algorithm>
#include <cmath>
#include <utility>

ofxSuperLogDisplay::ofxSuperLogDisplay() {
	enabled = false;
	minimized = true;
	autoDraw = true;

	MAX_NUM_LOG_LINES = DEFAULT_NUM_LOG_LINES;
	lastW = 1024;
	lastH = 768;

	widthPct = 0.85f;
	draggingWidth = scrolling = false;

	//init some default colors for the log lines
	float gain = 0.99;
	logColors[OF_LOG_VERBOSE] = ofColor(128) * gain;
	logColors[OF_LOG_NOTICE] = ofColor(60,130,240) * gain;
	logColors[OF_LOG_WARNING] = ofColor(250,250,6) * gain;
	logColors[OF_LOG_ERROR] = ofColor(240,0,0) * gain;
	logColors[OF_LOG_FATAL_ERROR] = ofColor(250,0,222) * gain;
	logColors[OF_LOG_SILENT] = ofColor(90) * gain;

	useColors = true;
	scrollY = 0;
	lineH = bitmapLineH;
	#ifdef USE_OFX_FONTSTASH
	font = NULL;
	#endif
	logLines.push_back(LogLine("", "", OF_LOG_WARNING));
	
	ofAddListener(ofEvents().keyPressed, this, &ofxSuperLogDisplay::onKeyPressed);
}

ofxSuperLogDisplay::~ofxSuperLogDisplay() {}


void ofxSuperLogDisplay::onKeyPressed(ofKeyEventArgs & k){
	if(k.key == '+' || k.key == '-'){
		// Track draws so manually rendered logs can also receive these shortcuts.
		if(minimized || !lastExpandedDrawFrame || ofGetFrameNum() - *lastExpandedDrawFrame > 1) return;

		const int direction = k.key == '+' ? 1 : -1;
		const float oldLineH = lineH;
		#ifdef USE_OFX_SLUG
		if(slugFont){
			setSlugFontSize(std::max(1.0f, fontSize + direction));
		}else
		#endif
		#ifdef USE_OFX_FONTSTASH
		if(font){
			setFont(font, std::max(1.0f, fontSize + direction));
		}else
		#endif
		{
			bitmapScaleSteps = std::max(5, bitmapScaleSteps + direction);
			updateBitmapMetrics();
		}
		const float lineHeightRatio = lineH / oldLineH;
		scrollY *= lineHeightRatio;
		targetScrollY *= lineHeightRatio;
		inertia *= lineHeightRatio;
		return;
	}
	if (k.key == OF_KEY_DOWN || k.key == OF_KEY_UP) {
		float speedUp = ofGetKeyPressed(OF_KEY_SHIFT) ? 10.0 : 1.0;
		float offset = speedUp * ((k.key == OF_KEY_DOWN) ? 2 * lineH : -2 * lineH);
		targetScrollY += offset;
		targetScrollY = ofClamp(targetScrollY, -maxScrollY, 0);
	}
	if (k.key == OF_KEY_END) {
		targetScrollY = 0;
	}
	if (k.key == OF_KEY_HOME) {
		targetScrollY = -maxScrollY;
	}
	if (k.key == OF_KEY_PAGE_DOWN) {
		targetScrollY = ofClamp(targetScrollY + 100 * lineH, -maxScrollY, 0);
	}
	if (k.key == OF_KEY_PAGE_UP) {
		targetScrollY = ofClamp(targetScrollY - 100 * lineH, -maxScrollY, 0);
	}
	if (k.key == 't') {
		displayTimes ^= true;
	}
	if(k.key == 'c'){
		clearLog();
	}
}

void ofxSuperLogDisplay::setScrollPosition(float pct){

	targetScrollY = ofMap(pct, 0, 1, -maxScrollY, 0, true);
}

#ifdef USE_OFX_FONTSTASH
void ofxSuperLogDisplay::setFont(ofxFontStash* f, float fontSize_){
	if(!ofIsGLProgrammableRenderer() && f && (font != f || fontSize != fontSize_)){
		font = f;
		#ifdef USE_OFX_SLUG
		slugFont = nullptr;
		#endif
		fontSize = fontSize_;
		ofRectangle r = font->getBBox("MMMMMMMMMM", fontSize, 0, 0);
		lineH = r.height * 1.4; //find line height with "M" char
		if(lineH <= 0){
			ofLogError("ofxSuperLogDisplay") << "FontStash lineH reported 0!";
			lineH = 20;
		}
		charW = r.width / 10.0;
	}else{
		if(ofIsGLProgrammableRenderer()){
			ofLogError("ofxSuperLogDisplay") << "Can't use ofxFontStash with the Programmable Renderer!";
		}
	}
}
#endif

#ifdef USE_OFX_SLUG
bool ofxSuperLogDisplay::setFont(ofxSlug* renderer, const std::string& fontID, float size){
	if(!renderer){
		if(slugFont){
			slugFont = nullptr;
			updateBitmapMetrics();
		}
		return true;
	}
	if(!ofIsGLProgrammableRenderer() || !renderer->isFontLoaded(fontID) || !std::isfinite(size) || size <= 0.0f){
		ofLogError("ofxSuperLogDisplay") << "Slug requires a loaded font, a positive size, and the programmable renderer.";
		return false;
	}

	slugFont = renderer;
	slugFontID = fontID;
	#ifdef USE_OFX_FONTSTASH
	font = nullptr;
	#endif
	setSlugFontSize(size);
	return true;
}

void ofxSuperLogDisplay::setSlugFontSize(float size){
	fontSize = size;
	const ofxSlug::Style style(slugFontID, fontSize);
	charW = slugFont->parseText("M", style).front().advance;
	lineH = fontSize * 1.2f;
}
#endif

void ofxSuperLogDisplay::updateBitmapMetrics(){
	const float bitmapScale = bitmapScaleSteps / 10.0f;
	lineH = bitmapLineH * bitmapScale;
	charW = bitmapCharW * bitmapScale;
}

void ofxSuperLogDisplay::setMaxNumLogLines(int maxNumLogLines) {
	ofScopedLock lock(mutex);
	MAX_NUM_LOG_LINES = maxNumLogLines > 0 ? maxNumLogLines : 0;
}

void ofxSuperLogDisplay::setEnabled(bool enabled) {

	if(enabled==this->enabled) return;
	ofLogNotice("ofxSuperLogDisplay")	<< "enable log display: " << enabled;
	this->enabled = enabled;
	if(enabled) {
		ofAddListener(ofEvents().mousePressed, this, &ofxSuperLogDisplay::mousePressed, OF_EVENT_ORDER_BEFORE_APP);
		ofAddListener(ofEvents().mouseDragged, this, &ofxSuperLogDisplay::mouseDragged, OF_EVENT_ORDER_BEFORE_APP);
		ofAddListener(ofEvents().mouseReleased, this, &ofxSuperLogDisplay::mouseReleased, OF_EVENT_ORDER_BEFORE_APP);
		if(autoDraw){
			ofAddListener(ofEvents().draw, this, &ofxSuperLogDisplay::draw, OF_EVENT_ORDER_AFTER_APP + 10);
		}
	} else {
		lastExpandedDrawFrame.reset();
		ofRemoveListener(ofEvents().mousePressed, this, &ofxSuperLogDisplay::mousePressed, OF_EVENT_ORDER_BEFORE_APP);
		ofRemoveListener(ofEvents().mouseDragged, this, &ofxSuperLogDisplay::mouseDragged, OF_EVENT_ORDER_BEFORE_APP);
		ofRemoveListener(ofEvents().mouseReleased, this, &ofxSuperLogDisplay::mouseReleased, OF_EVENT_ORDER_BEFORE_APP);
		if(autoDraw){
			ofRemoveListener(ofEvents().draw, this, &ofxSuperLogDisplay::draw, OF_EVENT_ORDER_AFTER_APP + 10);
		}
	}
}

bool ofxSuperLogDisplay::isEnabled() {
	return enabled;
}


void ofxSuperLogDisplay::clearLog(){
	mutex.lock();
	logLines.clear();
	logLines.push_back(LogLine("", "", OF_LOG_WARNING));
	mutex.unlock();
}

void ofxSuperLogDisplay::log(ofLogLevel level, const string & module, const string & message) {

	mutex.lock();
	if(module.size() > maxModuleLen){
		maxModuleLen = module.size();
	}
	if(message.find('\n') == -1) {
		logLines.push_back(LogLine(module, message, level));
	} else {
		vector<string> lines = ofSplitString(message, "\n");
		string emptyModName;
		//emptyModName.append(maxModuleLen, ' ');

		for(size_t i = 0; i < lines.size(); i++) {
			if(i==0) {
				logLines.push_back(LogLine(module, lines[0], level));
			} else {
				logLines.push_back(LogLine(module, lines[i], level));
			}
		}
	}
	while(logLines.size() > MAX_NUM_LOG_LINES) {
		logLines.pop_front();
	}
	mutex.unlock();
}


void ofxSuperLogDisplay::log(ofLogLevel logLevel, const string & module, const char* format, ...) {
	va_list args;
	va_start(args, format);
	log(logLevel, module, format, args);
	va_end(args);
}

void ofxSuperLogDisplay::log(ofLogLevel logLevel, const string & module, const char* format, va_list args) {
	log(logLevel, module, ofVAArgsToString(format,args));
}


void ofxSuperLogDisplay::draw(ofEventArgs &e) {
	draw(ofGetWidth(), ofGetHeight());
}

void ofxSuperLogDisplay::setBgColor(ofColor bgColor){
	this->bgColor = bgColor;
}

void ofxSuperLogDisplay::draw(float screenW, float screenH) {

	lastW = screenW;
	lastH = screenH;

	deque<LogLine> linesCopy;
	size_t displayMaxModuleLen;
	size_t historySize;
	size_t firstCopiedIndex = 0;
	const float bottomOverscan = std::max(20.0f, lineH);

	mutex.lock();
	historySize = logLines.size();
	displayMaxModuleLen = maxModuleLen;
	if (!minimized && historySize && lineH > 0) {
		// Calculate scrolling against the complete history, then copy only the
		// viewport plus one boundary line used for the scrollbar.
		maxScrollY = std::max(0.0f, lineH * historySize - screenH);
		if(!scrolling){
			float filter = 0.85f;
			if(targetScrollY < -maxScrollY){
				targetScrollY = filter * targetScrollY + -maxScrollY * (1.0f - filter);
				inertia *= 0.6;
			}
			if(targetScrollY > 0){
				targetScrollY = targetScrollY * filter;
				inertia *= 0.6;
			}
			targetScrollY += inertia;
			inertia *= 0.97;
		}
		scrollY = ofLerp(scrollY, targetScrollY, 0.33);

		// pos counts backward from the newest entry. Include the bitmap baseline offset.
		const double lastPos = static_cast<double>(historySize - 1);
		const double firstPos = std::max(0.0, std::floor((-scrollY - bottomOverscan - 5.0) / lineH));
		const double endPos = std::max(0.0, std::min(lastPos, std::ceil((static_cast<double>(screenH) - scrollY) / lineH)));
		if (firstPos <= endPos && firstPos <= lastPos && endPos >= 0) {
			const size_t newestPos = static_cast<size_t>(firstPos);
			const size_t oldestPos = static_cast<size_t>(endPos);
			firstCopiedIndex = historySize - 1 - oldestPos;
			linesCopy.insert(linesCopy.end(), logLines.begin() + firstCopiedIndex,
			                 logLines.begin() + (historySize - newestPos));
		}
	}
	mutex.unlock();

	if(historySize == 0) return;

	ofPushStyle();
	ofEnableAlphaBlending();
	ofSetColor(bgColor);

	if(minimized) {
		minimizedRect.set(screenW - 150, screenH - 20, 150, 20);
		ofDrawRectangle(minimizedRect);
		ofSetColor(255);
		ofDrawBitmapString("+ [ Log ] ", minimizedRect.x + 10, minimizedRect.getBottom() - 4);
	} else {

		lastExpandedDrawFrame = ofGetFrameNum();
		dragSpeed *= 0.6;


		int x = screenW * (1. - widthPct);

		ofDrawRectangle(x, 0, ceil(1 + screenW * widthPct), screenH);

		const ofColor defaultTextColor(200);
		int pos = static_cast<int>(historySize - firstCopiedIndex - linesCopy.size());

		bool drawBitmap = true;
		#ifdef USE_OFX_SLUG
		drawBitmap = !slugFont;
		ofxSlug::Style slugStyle(slugFontID, fontSize);
		const float slugTabWidth = slugFont
			? slugFont->parseText(" ", slugStyle).front().advance * std::max(1, slugFont->tabWidth)
			: 0.0f;
		std::vector<ofxSlug::PositionedLine> slugLines;
		if(slugFont) slugLines.reserve(linesCopy.size() * 2);
		#endif
		#ifdef USE_OFX_FONTSTASH
		drawBitmap = drawBitmap && !font;
		std::vector<ofxFontStash::PositionedLine> fontStashLines;
		if(font) fontStashLines.reserve(linesCopy.size() * 2);
		#endif
		const auto flushText = [&](){
			#ifdef USE_OFX_SLUG
			if(slugFont && !slugLines.empty()){
				slugFont->drawPositionedLines(slugLines);
				slugLines.clear();
			}
			#endif
			#ifdef USE_OFX_FONTSTASH
			if(font && !fontStashLines.empty()){
				font->drawPositionedLines(fontStashLines, fontSize);
				fontStashLines.clear();
			}
			#endif
		};
		const float bitmapScale = bitmapScaleSteps / 10.0f;
		const auto bitmapMode = ofGetStyle().drawBitmapMode;
		const bool scaleBitmap = drawBitmap && bitmapScale != 1.0f;
		if(scaleBitmap){
			ofSetDrawBitmapMode(OF_BITMAPMODE_MODEL);
			ofPushMatrix();
			ofScale(bitmapScale, bitmapScale);
		}

		const auto drawText = [&](string text, float x, float y, const ofColor& color, bool inLogRows){
			#ifdef USE_OFX_SLUG
			if(slugFont){
				slugStyle.color = color;
				// Keep log indentation and tab stops when laying out each text run.
				slugLines.push_back({x, y, slugFont->parseText(text, slugStyle)});
				float width = 0;
				for(auto& item : slugLines.back().items){
					if(item.text == "\t" && slugTabWidth > 0.0f){
						const float nextTab = (std::floor(width / slugTabWidth + 0.0001f) + 1.0f) * slugTabWidth;
						item.advance = nextTab - width;
					}
					width += item.advance;
				}
				return;
			}
			#endif
			#ifdef USE_OFX_FONTSTASH
			if(font){
				fontStashLines.push_back({x, y, std::move(text), color});
				return;
			}
			#endif
			const float scale = inLogRows ? bitmapScale : 1.0f;
			ofSetColor(color);
			ofDrawBitmapString(text, x / scale, y / scale);
		};

		bool drawn = false;
		const float postModuleX = int((displayMaxModuleLen + 2.7) * charW);
		const float moduleX = x + (drawBitmap ? 20 : 22);
		const float messageX = x + (drawBitmap ? 20 : 16) + postModuleX;
		const string messagePrefix = drawBitmap ? ":" : "";

		for(int i = static_cast<int>(linesCopy.size()) - 1; i >= 0; --i, ++pos){
			const float rowY = screenH - pos * lineH - scrollY;
			const float baseline = rowY - 5.0f;
			const float cullY = drawBitmap ? baseline : rowY;
			if(cullY < 0){
				newestLineOnScreen = static_cast<int>(firstCopiedIndex + i);
				break;
			}
			if(cullY >= screenH + bottomOverscan) continue;

			if(!drawn){
				oldestLineOnScreen = static_cast<int>(firstCopiedIndex + i);
				drawn = true;
			}
			const auto& line = linesCopy[i];
			if(!line.module.empty()){
				const ofColor& moduleColor = useColors ? getColorForModule(line.moduleClean) : defaultTextColor;
				const int offset = charW * (displayMaxModuleLen - line.module.size());
				drawText(line.module + ":", moduleX + offset, baseline, moduleColor, true);
			}
			const ofColor& messageColor = useColors ? logColors[line.level] : defaultTextColor;
			const string time = displayTimes ? line.timeOfLog + " - " : "";
			drawText(messagePrefix + time + line.line, messageX, baseline, messageColor, true);
		}

		// Submit the rows before painting the scrollbar and its rotated help text.
		flushText();
		if(scaleBitmap){
			ofPopMatrix();
			ofSetDrawBitmapMode(bitmapMode);
		}

		ofSetColor(44, 255);
		int sepBarW = 20;
		float pad = 4.0;
		ofDrawRectangle(x, 0, sepBarW, screenH);
		ofSetColor(255);
		const float handleY = ofGetHeight()/2;
		ofDrawLine(x + 8, handleY - 10, x+8, handleY+10);
		ofDrawLine(x+12, handleY - 10, x+12, handleY+10);
		ofDrawBitmapString("x", screenW - screenW * widthPct + 6, screenH - 5);
		ofSetColor(0,0,0);
		float y1 = ofMap(oldestLineOnScreen, 1, historySize, pad, screenH, true);
		float y2 = ofMap(newestLineOnScreen, 1, historySize, pad, screenH, true);
		ofSetColor(255,64);
		ofDrawRectangle(x + pad, y1, sepBarW - 2 * pad, y2 - y1);
		ofPushMatrix();
		ofTranslate(x, screenH - 18);
		ofRotateDeg(-90, 0, 0, 1);
		const string helpMsg = "'t' times  'c' clear  '+/-' font size";
		if(drawBitmap) ofSetDrawBitmapMode(OF_BITMAPMODE_MODEL);
		drawText(helpMsg, 0, 15, ofColor::black, false);
		drawText(helpMsg, 1, 14, ofColor::white, false);
		flushText();
		ofPopMatrix();
	}
	ofPopStyle();
}


const ofColor& ofxSuperLogDisplay::getColorForModule(const string & modName){
	auto search = moduleColors.find(modName);
	if(search == moduleColors.end()){
		size_t sum = 0;
		for(size_t i = 0; i < modName.size(); i++){
			sum += modName[i];
		}
		ofColor c; c.setHsb((sum)%255, 255, 255);
		moduleColors[modName] = c;
		return moduleColors[modName];
	}
	return search->second;
}


bool ofxSuperLogDisplay::mousePressed(ofMouseEventArgs &e) {
	bool doingStuff = false;
	if(!minimized && ABS(e.x - (lastW * (1.0f - widthPct)))<20) {
		draggingWidth = true;
		mouseDragged(e);
		doingStuff = true;
	}
	if(!minimized && (e.x > (lastW * (1.0f - widthPct)))) {
		scrolling = true;
		prevY = e.y;
		inertia = 0;
		dragSpeed = 0;
		doingStuff = true;
	}
	return doingStuff;
}


bool ofxSuperLogDisplay::mouseDragged(ofMouseEventArgs &e) {
	int width;
	bool doingStuff = false;
	if(draggingWidth) {
		width = 10 + lastW - e.x;
		width = MAX(10, width);
		width = MIN(ofGetWidth() - 10, width);
		widthPct = width / lastW;
		doingStuff = true;
	}

	if(scrolling && !draggingWidth){
		dragSpeed = (e.y - prevY) * lineH * 0.25;
		inertia = -dragSpeed;
		targetScrollY -= dragSpeed;
		prevY = e.y;
		doingStuff = true;
	}
	return doingStuff;
}
	   
	   
bool ofxSuperLogDisplay::mouseReleased(ofMouseEventArgs &e) {
	bool doingStuff = false;
	if(minimized) {
		if(minimizedRect.inside(e.x, e.y)) {
			doingStuff = true;
			minimized = false;
		}
	} else {
		if(e.y > lastH - 20) {
			if(ABS(e.x - (lastW * (1.0f - widthPct))) < 20) {
				minimized = true;
				lastExpandedDrawFrame.reset();
				doingStuff = true;
			}
		}
		if(scrolling){
			inertia = -dragSpeed;
			doingStuff = true;
		}
	}
	draggingWidth = false;
	scrolling = false;
	return doingStuff;
}

void ofxSuperLogDisplay::setMinimized(bool minimized) {
	this->minimized  = minimized;
	if(minimized) lastExpandedDrawFrame.reset();
	inertia = 0;
	scrolling = false;
	scrollY = targetScrollY = 0;
}

bool ofxSuperLogDisplay::isMinimized() {
	return minimized;
}
