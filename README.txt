CLAUDE RESET ALARM — NATIVE WINDOWS VERSION

WHAT THIS IS
- A tiny native Windows desktop app written in C using the Win32 API.
- No Python runtime, Tkinter, browser runtime, or third-party GUI framework.
- One alarm at a time.
- Choose Hour, Minute, and AM/PM, then press Set Alarm.
- If the selected time has already passed today, the alarm is set for tomorrow.
- After setting the alarm, the window hides to the Windows system tray.
- Click the tray icon to open the app. Right-click it for Open / Exit.
- When the alarm is due, the window appears and Windows' system beep repeats.
- Snooze adds five minutes. Dismiss stops the alarm.
- Closing the window while an alarm is active hides it to the tray. Use Exit from
  the tray menu to quit the app (this also stops the alarm).

RESOURCE USE
This avoids the Python interpreter and uses only the Windows API plus the C
runtime linked into the executable. The alarm is driven by a Windows UI timer;
there is no separate worker thread or busy-wait loop. It cannot use literally
zero memory, but it should be substantially lighter than a packaged Tkinter app.

BUILD THE EXE ONLINE (NO LOCAL COMPILER REQUIRED)
1. Sign in to GitHub and create a new repository. A private repository is fine.
2. Upload these files, keeping the folder structure exactly as supplied:
     ClaudeResetAlarm.c
     .github/workflows/build-windows.yml
3. Commit the files to the repository's default branch (usually main).
4. Open the repository's Actions tab.
5. Select "Build Claude Reset Alarm" on the left.
6. Click "Run workflow" and confirm with the green Run workflow button.
7. When the run finishes successfully, open that run and download the
   "ClaudeResetAlarm-windows" artifact. Extract the ZIP to get the EXE.

You do not need to install Python, Visual Studio, or a compiler to build it.
The actual compilation happens on a GitHub-hosted Windows runner, which supplies
the Windows build environment and Visual C++ toolchain. The workflow locates
that toolchain automatically, so it does not download a separate compiler.

NOTES
- This is a Windows app, not a macOS or Linux app.
- The alarm only runs while the app is running. Exiting the app or shutting
  down/restarting Windows stops the alarm; it does not install itself as a
  Windows service or create a scheduled task.
- The source and workflow are included so you can inspect what gets built.
