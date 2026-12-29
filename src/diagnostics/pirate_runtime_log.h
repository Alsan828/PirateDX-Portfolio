#pragma once

#include <filesystem>
#include <string>

// Event-only diagnostics for user-operated runs; no polling, screenshots or input driver.
std::string RuntimeDiagnosticUtf8(const wchar_t* value);
void WriteRuntimeDiagnostic(const char* event, const std::string& detail) noexcept;
// This is the caller's compile stamp; the build manifest supplies artifact identity.
void InitializeRuntimeDiagnostics(const char* buildStamp = __DATE__ " " __TIME__) noexcept;

// The diagnostics module owns the path; callers may inspect it for error reporting.
const std::filesystem::path& RuntimeDiagnosticPath() noexcept;
