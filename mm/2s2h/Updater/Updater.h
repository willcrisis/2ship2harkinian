#pragma once
// Modern Controls: checks this fork's GitHub releases and installs a newer one when the player asks for it.

#ifdef __cplusplus
namespace Updater {
void DrawMenu(); // Settings > General
}
extern "C" {
#endif

int Updater_HandleArgs(int argc, char** argv); // first thing in main: not zero, this process is done
void Updater_AfterExit(char** argv);           // last thing in main: starts the new version if one was installed

#ifdef __cplusplus
}
#endif
