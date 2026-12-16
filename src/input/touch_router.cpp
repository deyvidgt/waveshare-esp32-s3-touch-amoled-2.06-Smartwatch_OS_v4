#include "touch_router.h"
#include "../core.h"
#include "../screens/screen_manager.h"

// ============================================================================
// TOUCH ROUTER IMPLEMENTATION
// ============================================================================

// Global gesture recognizer instance
GestureRecognizer gestureRecognizer;

// Route touch event - main entry point
bool routeTouchEvent(const TouchEvent& rawEvent) {
  // Process through gesture recognizer
  TouchGesture recognizedGesture = gestureRecognizer.process(rawEvent);
  
  // Create enhanced event with recognized gesture
  TouchEvent event = rawEvent;
  if (recognizedGesture != TouchGesture::GESTURE_NONE) {
    event.gesture = recognizedGesture;
  }
  
  // Check for swipe on release
  if (!rawEvent.valid) {
    TouchGesture swipeGesture = gestureRecognizer.checkSwipeRelease();
    if (swipeGesture != TouchGesture::GESTURE_NONE) {
      event.valid = true;
      event.gesture = swipeGesture;
      event.x = gestureRecognizer.lastPoint.x;
      event.y = gestureRecognizer.lastPoint.y;
    }
  }
  
  // Global gestures (work on any screen)
  if (event.valid && event.gesture != TouchGesture::GESTURE_NONE) {
    // Global swipe down -> Control Center (from Watch Face or Menu)
    if (event.gesture == TouchGesture::GESTURE_SWIPE_DOWN && 
        (currentScreen == AppState::STATE_WATCH_FACE || currentScreen == AppState::STATE_MENU)) {
      setScreen(AppState::STATE_CONTROL_CENTER);
      return true;
    }
    
    // Global swipe up -> Watch Face (from Control Center)
    if (event.gesture == TouchGesture::GESTURE_SWIPE_UP && 
        currentScreen == AppState::STATE_CONTROL_CENTER) {
      setScreen(AppState::STATE_WATCH_FACE);
      return true;
    }
    
    // Global long press -> Menu (from Watch Face)
    if (event.gesture == TouchGesture::GESTURE_LONG_PRESS && 
        currentScreen == AppState::STATE_WATCH_FACE) {
      setScreen(AppState::STATE_MENU);
      return true;
    }
  }
  
  // Wake screen if off
  if (screenIsOff && event.valid) {
    screenIsOff = false;
    applyScreenBrightness();
    setScreen(previousScreen == AppState::STATE_AOD ? AppState::STATE_WATCH_FACE : previousScreen);
    return true;
  }
  
  // Route to screen-specific handler via screen manager
  return dispatchTouch(event);
}

// Initialize touch router
void initTouchRouter() {
  gestureRecognizer.reset();
}

// Touch dispatcher - calls screen-specific handler
bool dispatchTouch(const TouchEvent& event) {
  const ScreenRegistryEntry* def = getScreenDef(currentScreen);
  if (!def || !def->handler) {
    return false;
  }
  return def->handler(event);
}