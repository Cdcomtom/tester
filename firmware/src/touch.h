#pragma once
enum TouchEvent { TOUCH_NONE, TOUCH_TAP, TOUCH_LONG };
void touchBegin();
// Vrací událost dotyku a souřadnice místa, kde stisk začal
TouchEvent touchPoll(int &x, int &y);
