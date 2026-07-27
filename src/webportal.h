#pragma once
#include <Arduino.h>

// Brings up the "Termo-24-Config" open AP, a DNSServer catch-all (so any
// domain the OS probes resolves to this device, triggering the native
// "sign in to network" captive-portal popup), and a blocking web server
// that serves the setup form and saves to NVS.
//
// This function BLOCKS (it runs its own dnsServer/server loop) until the
// technician submits a valid config, at which point it calls ESP.restart()
// itself and never returns. It is only ever called from the "not yet
// configured" or "couldn't connect" branches in main.cpp — never from the
// normal telemetry loop.
void runConfigPortal();
