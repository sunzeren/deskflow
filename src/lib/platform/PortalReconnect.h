/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <gio/gio.h>

namespace deskflow {

// One pending attempt per remote desktop client, on the portal's GLib context.
class PortalReconnect
{
public:
  PortalReconnect() = default;
  ~PortalReconnect();
  PortalReconnect(const PortalReconnect &) = delete;
  PortalReconnect &operator=(const PortalReconnect &) = delete;

  void schedule(GSourceFunc callback, gpointer data, guint delayMs);
  void cancel();
  guint nextDelayMs();
  void reset();

private:
  static constexpr guint kInitialDelayMs = 1000;
  static constexpr guint kMaxDelayMs = 60000;
  guint m_delayMs = kInitialDelayMs;
  GSource *m_pending = nullptr;
  GDBusConnection *m_bus = nullptr;
  guint m_subscription = 0;
};

} // namespace deskflow
