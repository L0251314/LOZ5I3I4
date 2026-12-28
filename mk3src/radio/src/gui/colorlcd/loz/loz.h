// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>
struct _lv_obj_t;
class Window;
class ViewMain;
namespace loz {
class Deck;
uint32_t accent();
uint32_t shade();
const void* modelThumbnail(const char* filename);
Deck* attach(ViewMain*);
bool active(Deck*);
void shortcut(Deck*,int);
void visible(Deck*,bool);
void restore(Deck*);
bool splash(Window*);
void advanceSplash(unsigned);
void backIcon(Window*);
void styleReturn(_lv_obj_t*);
}

