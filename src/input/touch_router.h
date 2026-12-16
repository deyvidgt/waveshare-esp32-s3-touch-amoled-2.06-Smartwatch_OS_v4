#ifndef TOUCH_ROUTER_H
#define TOUCH_ROUTER_H

#include "../core.h"

// ============================================================================
// TOUCH ROUTER - Centralized touch event routing with gesture recognition
// ============================================================================

// Touch state machine for gesture recognition
enum class TouchState : uint8_t {
  IDLE,
  PRESSED,
  DRAGGING,
  LONG_PRESS_PENDING,
  LONG_PRESS_ACTIVE
};

struct TouchPoint {
  uint16_t x, y;
  uint32_t timestamp;
};

struct GestureRecognizer {
  TouchState state = TouchState::IDLE;
  TouchPoint startPoint = {0, 0, 0};
  TouchPoint lastPoint = {0, 0, 0};
  uint32_t pressStartTime = 0;
  uint8_t tapCount = 0;
  uint32_t lastTapTime = 0;
  
  // Thresholds
  static constexpr uint32_t LONG_PRESS_MS = 500;
  static constexpr uint32_t DOUBLE_TAP_MS = 300;
  static constexpr uint16_t DRAG_THRESHOLD = 10;
  static constexpr uint16_t SWIPE_THRESHOLD = 50;
  static constexpr uint32_t SWIPE_MAX_TIME_MS = 500;
  
  // Process touch event and return recognized gesture
  TouchGesture process(const TouchEvent& event) {
    if (!event.valid) {
      // No touch - check for tap completion
      if (state == TouchState::PRESSED || state == TouchState::LONG_PRESS_PENDING) {
        uint32_t now = millis();
        if (now - pressStartTime < LONG_PRESS_MS) {
          // Tap detected
          if (now - lastTapTime < DOUBLE_TAP_MS) {
            tapCount++;
          } else {
            tapCount = 1;
          }
          lastTapTime = now;
          
          TouchGesture result = (tapCount >= 2) ? TouchGesture::GESTURE_LONG_PRESS : TouchGesture::GESTURE_TAP;
          reset();
          return result;
        }
      }
      reset();
      return TouchGesture::GESTURE_NONE;
    }
    
    uint32_t now = event.timestamp;
    
    switch (state) {
      case TouchState::IDLE:
        // New touch
        startPoint = {event.x, event.y, now};
        lastPoint = startPoint;
        pressStartTime = now;
        state = TouchState::PRESSED;
        break;
        
      case TouchState::PRESSED:
        // Check for drag
        if (distance(startPoint.x, startPoint.y, event.x, event.y) > DRAG_THRESHOLD) {
          state = TouchState::DRAGGING;
        } else if (now - pressStartTime >= LONG_PRESS_MS) {
          state = TouchState::LONG_PRESS_ACTIVE;
          return TouchGesture::GESTURE_LONG_PRESS;
        }
        lastPoint = {event.x, event.y, now};
        break;
        
      case TouchState::DRAGGING:
        lastPoint = {event.x, event.y, now};
        break;
        
      case TouchState::LONG_PRESS_PENDING:
      case TouchState::LONG_PRESS_ACTIVE:
        // Stay in long press until release
        lastPoint = {event.x, event.y, now};
        break;
    }
    
    return TouchGesture::GESTURE_NONE;
  }
  
  // Check for swipe on release
  TouchGesture checkSwipeRelease() {
    if (state != TouchState::DRAGGING) return TouchGesture::GESTURE_NONE;
    
    uint32_t now = millis();
    if (now - startPoint.timestamp > SWIPE_MAX_TIME_MS) return TouchGesture::GESTURE_NONE;
    
    int16_t dx = lastPoint.x - startPoint.x;
    int16_t dy = lastPoint.y - startPoint.y;
    uint16_t dist = distance(startPoint.x, startPoint.y, lastPoint.x, lastPoint.y);
    
    if (dist < SWIPE_THRESHOLD) return TouchGesture::GESTURE_NONE;
    
    TouchGesture gesture = TouchGesture::GESTURE_NONE;
    if (abs(dx) > abs(dy)) {
      gesture = (dx > 0) ? TouchGesture::GESTURE_SWIPE_RIGHT : TouchGesture::GESTURE_SWIPE_LEFT;
    } else {
      gesture = (dy > 0) ? TouchGesture::GESTURE_SWIPE_DOWN : TouchGesture::GESTURE_SWIPE_UP;
    }
    
    reset();
    return gesture;
  }
  
  void reset() {
    state = TouchState::IDLE;
    startPoint = {0, 0, 0};
    lastPoint = {0, 0, 0};
    pressStartTime = 0;
  }
  
private:
  uint16_t distance(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2) {
    int16_t dx = x2 - x1;
    int16_t dy = y2 - y1;
    return sqrt(dx*dx + dy*dy);
  }
};

// Global gesture recognizer instance (defined in touch_router.cpp)
extern GestureRecognizer gestureRecognizer;

// ============================================================================
// TOUCH ROUTER FUNCTIONS (declarations)
// ============================================================================

// Process touch event through gesture recognizer and route to screen handler
bool routeTouchEvent(const TouchEvent& rawEvent);

// Initialize touch router
void initTouchRouter();

// Touch dispatcher - calls screen-specific handler
bool dispatchTouch(const TouchEvent& event);

#endif // TOUCH_ROUTER_H