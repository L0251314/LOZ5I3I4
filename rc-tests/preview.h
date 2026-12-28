// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// The desktop shell can talk only to the EdgeTX simulator, not to a device.
namespace localPreview {
void start();
void stop();
void setFlight(int api);
void press(const char* key,bool down);
void turn(int steps);
void touch(int mode,int x,int y);
void snapshot(void* rgb565);
int display(bool selfCheck);
}

