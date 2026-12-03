#pragma once

#include <windows.h>

bool InstallAudioOptionsHooks();
void UninstallAudioOptionsHooks();

bool InstallTelemetryHook();
void UninstallTelemetryHook();

bool InstallOverlayHook();
void UninstallOverlayHook();

bool InitSharedMemoryAndSidecar();
void ShutdownSharedMemoryAndSidecar();
void SyncSharedSettings();
void TriggerVoicePreview();
void UpdateBackgroundTick();
void EnsureSidecarState();
