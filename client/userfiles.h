#pragma once
#ifndef SAMP_USERFILES_H
#define SAMP_USERFILES_H

// Per-user data lives in "%USERPROFILE%\Documents\Grand Theft Auto SA User
// Files": config.ini, screenshots\ and chatlog-YYYY-MM-DD.txt.

// Resolves the folder (creating it and screenshots\), and loads config.ini.
// Safe to call more than once.
void UserFiles_Init();

// Folder path without a trailing separator. Never NULL after UserFiles_Init.
const char *UserFiles_GetPath();

// Chat mirror switch, from config.ini "chatlog" (default 1).
int ChatLog_IsEnabled();

// Appends one timestamped line to today's chatlog file.
void ChatLog_Append(const char *szLine);

// Screenshot switch, from config.ini "screenshots" (default 1).
int Screenshot_IsEnabled();

// Milliseconds between network stats lines, from config.ini
// "netstats_interval" (default 30000, minimum 1000).
int NetStats_GetInterval();

#endif
