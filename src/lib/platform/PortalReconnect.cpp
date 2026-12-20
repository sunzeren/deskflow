/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/PortalReconnect.h"

#include <algorithm>

namespace deskflow {

PortalReconnect::~PortalReconnect()
{
  cancel();
}

guint PortalReconnect::nextDelayMs()
{
  const auto delay = m_delayMs;
  m_delayMs = std::min(m_delayMs * 2, kMaxDelayMs);
  return delay;
}

void PortalReconnect::reset()
{
  m_delayMs = kInitialDelayMs;
}

void PortalReconnect::cancel()
{
  if (m_subscription) {
    g_dbus_connection_signal_unsubscribe(m_bus, m_subscription);
    m_subscription = 0;
  }
  g_clear_object(&m_bus);
  if (m_pending) {
    g_source_destroy(m_pending);
    g_clear_pointer(&m_pending, g_source_unref);
  }
}

void PortalReconnect::schedule(GSourceFunc callback, gpointer data, guint delayMs)
{
  cancel();
  m_pending = delayMs ? g_timeout_source_new(delayMs) : g_idle_source_new();
  g_source_set_callback(m_pending, callback, data, nullptr);

  // A screensaver hint may expedite a pending retry. Never require a particular
  // desktop, or infer permission to capture input from the screen state.
  if (delayMs > kInitialDelayMs)
    m_bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
  if (m_bus) {
    // A queued signal can outlive the client. Only retain the one-shot source.
    m_subscription = g_dbus_connection_signal_subscribe(
        m_bus, "org.freedesktop.ScreenSaver", "org.freedesktop.ScreenSaver", "ActiveChanged",
        "/org/freedesktop/ScreenSaver", nullptr, G_DBUS_SIGNAL_FLAGS_NONE,
        [](GDBusConnection *, const char *, const char *, const char *, const char *, GVariant *params, gpointer data) {
          auto *source = static_cast<GSource *>(data);
          if (!g_variant_is_of_type(params, G_VARIANT_TYPE("(b)")) || g_source_is_destroyed(source))
            return;

          gboolean active;
          g_variant_get(params, "(b)", &active);
          if (!active)
            g_source_set_ready_time(source, 0);
        },
        g_source_ref(m_pending), [](gpointer data) { g_source_unref(static_cast<GSource *>(data)); }
    );
  }
  g_source_attach(m_pending, nullptr);
}

} // namespace deskflow
