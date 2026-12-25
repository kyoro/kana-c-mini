#pragma once
#include <string>
void consoleBegin();
// Waits for a line on UART0. False if it was too long and thrown away.
bool consoleReadLine(std::string &line);
