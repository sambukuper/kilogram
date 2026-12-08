// This is the source code of KiloGram for Desktop.
//
// We do not and cannot prevent the use of our code,
// but be respectful and credit the original author.
//
#pragma once

namespace AyuFeatures::WsProxy {

// The bundled tg-ws-proxy-rs binary is available on this platform
// (Windows and Linux ship it; macOS does not).
[[nodiscard]] bool Available();

// Call once at application startup, after the app settings are read.
// Starts the bundled proxy when the toggle was left on. On the first
// run it also enables the proxy for users in Russia, once only.
void Init();

// Current state of the toggle. Off by default; off means a direct
// connection exactly like without the proxy, no local process runs.
[[nodiscard]] bool Enabled();
[[nodiscard]] rpl::producer<bool> EnabledValue();

// Switches the toggle. Turning it on starts the bundled proxy on
// 127.0.0.1:1443 and routes the client through it; turning it off
// stops the proxy process and restores the previous proxy settings.
void SetEnabled(bool enabled);

} // namespace AyuFeatures::WsProxy
