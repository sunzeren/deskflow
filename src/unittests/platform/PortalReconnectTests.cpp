/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PortalReconnectTests.h"

#include "platform/PortalReconnect.h"

#include <QStandardPaths>

namespace {
gboolean countAttempt(gpointer data)
{
  ++*static_cast<int *>(data);
  return G_SOURCE_REMOVE;
}

void dispatchPending()
{
  while (g_main_context_iteration(nullptr, false)) {
  }
}
} // namespace

void PortalReconnectTests::repeatedFailures_backOffUntilCapped()
{
  deskflow::PortalReconnect retry;
  for (auto delay : {1000u, 2000u, 4000u, 8000u, 16000u, 32000u})
    QCOMPARE(retry.nextDelayMs(), delay);

  for (int i = 0; i < 100000; ++i)
    QCOMPARE(retry.nextDelayMs(), 60000u);
}

void PortalReconnectTests::successfulSession_resetsDelay()
{
  deskflow::PortalReconnect retry;
  retry.nextDelayMs();
  retry.nextDelayMs();
  retry.reset();
  QCOMPARE(retry.nextDelayMs(), 1000u);
}

void PortalReconnectTests::replacingPendingAttempt_onlyRunsLatest()
{
  int oldAttempts = 0;
  int newAttempts = 0;
  deskflow::PortalReconnect retry;
  retry.schedule(countAttempt, &oldAttempts, 0);
  retry.schedule(countAttempt, &newAttempts, 0);
  dispatchPending();
  QCOMPARE(oldAttempts, 0);
  QCOMPARE(newAttempts, 1);
}

void PortalReconnectTests::destruction_cancelsPendingAttempt()
{
  int attempts = 0;
  {
    deskflow::PortalReconnect retry;
    retry.schedule(countAttempt, &attempts, 0);
  }
  dispatchPending();
  QCOMPARE(attempts, 0);
}

void PortalReconnectTests::screenSaverInactive_expeditesSingleRetry()
{
  if (QStandardPaths::findExecutable("dbus-daemon").isEmpty())
    QSKIP("A private test bus requires dbus-daemon");

  g_autoptr(GTestDBus) testBus = g_test_dbus_new(G_TEST_DBUS_NONE);
  g_test_dbus_up(testBus);
  g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
  QVERIFY(bus);
  g_autoptr(GVariant) reply = g_dbus_connection_call_sync(
      bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "RequestName",
      g_variant_new("(su)", "org.freedesktop.ScreenSaver", 0u), G_VARIANT_TYPE("(u)"), G_DBUS_CALL_FLAGS_NONE, 2000,
      nullptr, nullptr
  );
  QVERIFY(reply);

  int attempts = 0;
  deskflow::PortalReconnect retry;
  retry.schedule(countAttempt, &attempts, 60000);
  for (int i = 0; i < 2; ++i) {
    QVERIFY(g_dbus_connection_emit_signal(
        bus, nullptr, "/org/freedesktop/ScreenSaver", "org.freedesktop.ScreenSaver", "ActiveChanged",
        g_variant_new("(b)", false), nullptr
    ));
  }
  QTRY_VERIFY_WITH_TIMEOUT((dispatchPending(), attempts == 1), 2000);
  dispatchPending();
  QCOMPARE(attempts, 1);
}

QTEST_APPLESS_MAIN(PortalReconnectTests)
