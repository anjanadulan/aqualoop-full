# AquaLoop — Smart IoT Greywater Treatment & Monitoring Prototype

> **Safety Boundary & Disclaimer**
>
> AquaLoop (`AQL-01`) is a **closed-loop educational demonstration prototype** using **synthetic test water only**. It does **not** certify water as safe, potable, drinkable, disinfected, or suitable for irrigation or real reuse.
> - **Turbidity** is measured as a **relative optical index** (not verified NTU).
> - The enclosed **395–400 nm UVA chamber** is a visual automation demonstration stage only and makes **no disinfection or bacterial-reduction claim**.
> - **Emergency stop (E-stop)** is strictly **physical hardware only** and cannot be triggered or bypassed in software.
> - Never use output water for plants, people, or animals; drain to an approved sink or labelled disposal container after testing.

---

## Table of Contents

1. [Project Overview](#1-project-overview)
2. [System Architecture & Process Flow](#2-system-architecture--process-flow)
3. [Mechanical Layout & Filtration Stages](#3-mechanical-layout--filtration-stages)
4. [Hardware, Sensors & Actuators](#4-hardware-sensors--actuators)
5. [ESP32 Pinout & Electrical Safety](#5-esp32-pinout--electrical-safety)
6. [Operating Sequence & Safety Interlocks](#6-operating-sequence--safety-interlocks)
7. [Cloud, Firebase RTDB Schema & Web Dashboard](#7-cloud-firebase-rtdb-schema--web-dashboard)
8. [Calibration & Verification Plan](#8-calibration--verification-plan)
9. [Bill of Materials & Budget Summary](#9-bill-of-materials--budget-summary)
10. [Team Roles & 10-Week Timeline](#10-team-roles--10-week-timeline)
11. [Getting Started (Web & ESP32 Setup)](#11-getting-started-web--esp32-setup)
12. [Firebase Security Checklist](#12-firebase-security-checklist)
13. [Pre-Run & Post-Run Checklists](#13-pre-run--post-run-checklists)
14. [Repository Structure & Documentation](#14-repository-structure--documentation)
15. [Known Limitations & Future Work](#15-known-limitations--future-work)
16. [References](#16-references)

---

## 1. Project Overview

**AquaLoop** is a four-person university IoT engineering project designed around a single **ESP32 DevKit** controlling a complete **two-tank greywater treatment demonstration rig** with real-time cloud telemetry and operator controls.

Unlike single-sensor student monitors, AquaLoop integrates:
- **Physical process control:** Automated intake, filtration, transfer, optical sensing, enclosed UVA stage switching, and gated demonstration discharge.
- **Layered safety:** Independent hardware float switches, no-flow detection, fail-closed normally closed (NC) valves, branch fuses, and a physical latching E-stop cutting the 12 V actuator rail.
- **Local-first resilience:** All safety decisions execute locally on the ESP32 and remain active even if Wi-Fi, Firebase, or the dashboard disconnects.
- **Live IoT Web Control Panel:** Next.js 16 / React 19 dashboard secured by Firebase Authentication with live Firebase Realtime Database synchronization, alarms, trends, and remote operator requests.

### Scope Summary

| Included | Excluded |
| --- | --- |
| Two-tank synthetic-water filtration demonstrator | Real household greywater or building plumbing |
| Ultrasonic level + independent float-switch protection | Drinking-water, irrigation, or reuse certification |
| Flow, pH, TDS, temperature & custom TSL235R optical index | Pathogen detection or validated UV-C disinfection |
| Local ESP32 state machine, interlocks & physical E-stop | Software E-stop or unattended operation |
| Firebase Auth, Realtime Database & Next.js dashboard | Automatic chemical dosing |

---

## 2. System Architecture & Process Flow

![AquaLoop Two-Tank System Diagram](outputs/AquaLoop_Two_Tank_System_Diagram_v3.png)

### End-to-End Block Diagram

```mermaid
flowchart LR
  SRC["Synthetic Test Water"] --> VIN["12 V NC Inlet Valve"]
  VIN --> T1["Tank 1: Greywater<br/>(JSN-SR04T + Low Float)"]
  T1 --> MESH["Coarse Mesh Strainer"]
  MESH --> PUMP["12 V Water Pump<br/>(600 L/h max)"]
  PUMP --> FLOW["YF-S201 Flow Sensor"]
  FLOW --> SED["5 µm Sediment Filter"]
  SED --> CARB["Activated-Carbon Filter"]
  CARB --> OPT["TSL235R + 860 nm IR<br/>90° Optical Cell"]
  OPT --> UVA["Enclosed 395–400 nm<br/>UVA Demo Chamber"]
  UVA --> T2["Tank 2: Purified Demo Tank<br/>(JSN-SR04T + High Float + pH / TDS / DS18B20)"]
  T2 --> VOUT["12 V NC Outlet Valve"]
  VOUT --> CATCH["Labelled Catch Container"]

  ESP["ESP32 DevKit"] --- SENS["All Sensors & Float Switches"]
  ESP --> DRV["4× D4184 MOSFET Drivers"]
  DRV --> PUMP & VIN & VOUT & UVA
  ESTOP["Physical Latching E-Stop"] -. "Cuts 12 V actuator rail" .-> DRV
  ESP <-->|"Firebase Auth + RTDB"| FB["Firebase<br/>(Auth + Realtime Database)"]
  FB <-->|"Live Sync & Requests"| UI["Next.js Control Panel<br/>(Web/aqualoop)"]
```

> **Transport Note:** The proposal also outlines an optional local Mosquitto MQTT broker + gateway layer (`aqualoop/telemetry`, `state`, `alarm`, `command`, `ack`). The current live build connects the ESP32 and Next.js dashboard directly through **Firebase Authentication** and **Firebase Realtime Database**.

---

## 3. Mechanical Layout & Filtration Stages

Two lidded, vented tanks sit side-by-side on a water-resistant wet deck with a spill catch tray; the electronics enclosure is mounted **raised above the tank rims and outside the splash zone** with drip loops on every cable.

```text
Synthetic test-water source
  -> Normally closed 12 V inlet valve
  -> Tank 1 [JSN-SR04T ultrasonic level + PP low-level float switch]
  -> Coarse mesh strainer (protects pump intake)
  -> 12 V DC water pump
  -> YF-S201 inline flow sensor (immediately after pump, before filters)
  -> 5 µm sediment filter housing & cartridge
  -> Activated-carbon filter housing & cartridge
  -> Opaque 90° optical sample chamber [860 nm IR LED + TSL235R]
  -> Enclosed 395–400 nm UVA demonstration chamber (dry LEDs, sealed water path)
  -> Tank 2 [JSN-SR04T ultrasonic level + PP high-level float + pH + TDS + DS18B20]
  -> Normally closed 12 V outlet valve
  -> Labelled catch container for disposal
```

### Key Mechanical Notes

- **Valve head pressure:** Pilot-operated 12 V NC solenoid valves typically require ≥ `0.02 MPa` minimum pressure; gravity-fed paths must be tested at working head and swapped for direct-acting or motorized low-pressure valves if needed.
- **Optical cell isolation:** The TSL235R and 860 nm IR LED sit at 90° inside a light-tight matte-black enclosure outside the water path. Ambient light is cancelled using LED-off (`darkFrequency`) subtraction and bubble settling.
- **UVA enclosure:** Built as a fully opaque enclosure around a sealed transparent tube so LEDs remain dry and never expose operators to direct beam viewing.

---

## 4. Hardware, Sensors & Actuators

### 4.1 Sensors

| Sensor / Module | Qty | Location | Purpose |
| --- | ---: | --- | --- |
| Waterproof ultrasonic (`JSN-SR04T`) | 2 | Above Tank 1 & Tank 2 | Continuous water level percentage calculation |
| PP float switch | 2 | Inside Tank 1 & Tank 2 | Independent hardware dry-run (Tank 1 low) & overflow (Tank 2 high) protection |
| `YF-S201` Hall-effect flow sensor | 1 | Immediately after pump | Flow rate (L/min), estimated cycle volume, and no-flow fault detection |
| Analog pH module & probe | 1 | Tank 2 | Acidity/alkalinity monitoring (2-point calibrated in pH 4.00 & 7.00 buffers) |
| Analog TDS module & probe | 1 | Tank 2 | Conductivity-derived dissolved solids estimate (ppm) |
| Waterproof `DS18B20` temperature probe | 1 | Tank 2 | Water temperature (°C) & TDS temperature compensation |
| `TSL235R` + `860 nm` IR LED module | 1 | After carbon filter | 90° scattered-light relative turbidity index (not verified NTU) |

### 4.2 Actuators & Indicators

| Actuator / Module | Qty | Location | Purpose |
| --- | ---: | --- | --- |
| 12 V NC inlet solenoid valve | 1 | Before Tank 1 | Controls intake; fails closed on power loss |
| 12 V NC outlet solenoid valve | 1 | After Tank 2 | Releases demonstration output only after checks pass; fails closed |
| 12 V, 600 L/h water pump | 1 | After Tank 1 mesh strainer | Transfers water through flow sensor and filter cartridges |
| Enclosed 395–400 nm UVA LED module | 1 | Before Tank 2 | Switches on during confirmed flow (demo stage only) |
| Piezo buzzer | 1 | Control enclosure | Local audible fault/alarm indication |

### 4.3 Controller & Power Electronics

| Component | Qty | Purpose |
| --- | ---: | --- |
| Classic `ESP32-WROOM` DevKit (30-pin) | 1 | Sensor acquisition, local finite-state machine, interlocks, Wi-Fi/Firebase |
| `ADS1115` 16-bit I2C ADC | 1 | Clean 3.3 V-safe analog sampling for pH and TDS (avoids ESP32 ADC2/Wi-Fi conflict) |
| `D4184` single-load MOSFET driver modules | 4 | Isolated 3.3 V logic switching for pump, inlet valve, outlet valve, and UVA stage |
| Enclosed 12 V, 5 A SMPS + `LM2596S` 12 V→5 V buck | 1 + 1 | Separate 12 V actuator rail and regulated logic/sensor supply |
| Physical latching E-stop + branch fuses | 1 set | Hardware actuator power cutoff and per-branch overcurrent protection |

---

## 5. ESP32 Pinout & Electrical Safety

### Draft ESP32 Pin Map (`ESP32-WROOM` without PSRAM)

| Function | Interface / Pin | Notes |
| --- | --- | --- |
| `ADS1115` I2C Bus | `GPIO21` (SDA), `GPIO22` (SCL) | 3.3 V logic |
| pH / TDS Sensors | `ADS1115 A0` / `ADS1115 A1` | Scale any output exceeding ADS1115 input range |
| Tank 1 Ultrasonic (`JSN-SR04T`) | `GPIO18` (TRIG), `GPIO19` (ECHO) | Level-shift 5 V echo to 3.3 V |
| Tank 2 Ultrasonic (`JSN-SR04T`) | `GPIO16` (TRIG), `GPIO17` (ECHO) | Verify pin availability on board variant; level-shift echo |
| Tank 1 Low Float / Tank 2 High Float | `GPIO34` / `GPIO35` | Input-only pins — require external pull-up/pull-down resistors |
| `YF-S201` Flow Sensor | `GPIO32` | Level-shift 5 V pulse output to 3.3 V |
| `TSL235R` Pulse Output | `GPIO27` | Frequency measurement (dark vs LED-on subtraction) |
| `DS18B20` Temperature | `GPIO4` | 1-Wire bus with 4.7 kΩ pull-up to 3.3 V |
| Pump / Inlet / Outlet / UVA Drivers | `GPIO25` / `GPIO26` / `GPIO33` / `GPIO14` | Via `D4184` MOSFET modules with gate pulldowns |
| Local Buzzer | `GPIO13` | Transistor-driven |

### Power & Electrical Safety Rules

```text
230 V AC Mains (RCD/GFCI protected, kept off wet deck)
  └── Certified Enclosed 12 V, 5 A DC Power Supply
        ├── Main Fuse ──> Latching Hardware E-Stop ──> Fused 12 V Actuator Bus (Pump, Valves, UVA)
        └── Separately Fused Buck Converter (12 V -> 5 V) ──> ESP32 & Sensor Logic (stays on during E-stop)
```

- **No exposed mains voltage** anywhere on the rig.
- **No 5 V signals directly on ESP32 GPIO pins** — use dividers or level shifters on ultrasonic echo and flow pulse lines.
- **Inductive load protection:** Route pump/valve current separately from analog pH/TDS cables; use star grounding, flyback suppression, and 100 kΩ MOSFET gate pulldowns so outputs stay **OFF** during ESP32 boot/reset.
- **Hardware E-stop independence:** Cuts the 12 V actuator rail directly while keeping ESP32 logic powered to report the stop condition.

---

## 6. Operating Sequence & Safety Interlocks

### 7-State Operating Sequence

1. **Self-Test:** Boot with all actuators OFF; validate sensors and float inputs; enter `FAULT` on critical failure.
2. **Fill Tank 1:** Open NC inlet valve until Tank 1 reaches the configured ultrasonic setpoint.
3. **Prepare Transfer:** Verify Tank 1 low float is clear, Tank 2 has free capacity, and no fault is active.
4. **Filter & Transfer:** Start pump → require flow pulses within **3 seconds** → enable enclosed UVA demo light only while flow is confirmed → monitor flow and relative turbidity continuously.
5. **Stop Transfer:** Immediately stop pump and UVA on low float, high float, no flow, turbidity limit breach, sensor fault, max pump runtime, or stop command.
6. **Assess Tank 2:** Settle for ~30 seconds, read temperature (`DS18B20`), then sample pH and TDS sequentially to prevent cross-probe interference.
7. **Controlled Demonstration Outlet:** Permit outlet valve opening only when configured demonstration checks pass and no fault is active; discharge only to a labelled disposal catch container.

### Interlock Matrix

| Condition | Local / UI Behavior |
| --- | --- |
| Tank 1 level ≤ `15%` (`lowFloat: false`) | Displays `Low level` warning; manual pump start still permitted until float switch triggers |
| Tank 1 `lowFloat: true` | Shows red `Water Level too low` badge & `Low float triggered — pump cannot start`; stops/blocks pump and UVA |
| Tank 2 level ≥ `90%` (`highFloat: false`) | Displays `High level` warning; pump remains allowed until high float triggers |
| Tank 2 `highFloat: true` | Shows red `Water Level too high` badge & `High float triggered — pump cannot start`; stops/blocks pump and inlet |
| No flow within 3–5 s of pump start | Stops pump & UVA; latches `NO_FLOW` critical alarm |
| Sensor `null` or out of physical range | UI shows `—` + `Sensor fault` badge (never displays stale or fake `0`) |
| Wi-Fi / Firebase / Dashboard offline | Local ESP32 interlocks remain active; dashboard locks controls and shows Offline banner |
| Power loss | NC valves close automatically; all powered actuators stop |

---

## 7. Cloud, Firebase RTDB Schema & Web Dashboard

### Live Firebase Realtime Database Schema

The ESP32 and web dashboard communicate over four RTDB nodes:

```json
{
  "devices": {
    "inletValve": false,
    "outletValve": false,
    "uvaLight": false,
    "waterPump": false
  },
  "sensors": {
    "flowLpm": 0,
    "ph": 0,
    "tdsPpm": 0,
    "temperatureC": 0,
    "turbidityIndex": 0
  },
  "system": {
    "esp32Online": false,
    "lastUpdate": 0,
    "mode": "auto"
  },
  "tanks": {
    "filtered": {
      "highFloat": false,
      "levelPercent": 0
    },
    "greywater": {
      "levelPercent": 0,
      "lowFloat": true
    }
  }
}
```

### Heartbeat & Offline Detection

- The ESP32 sets `/system/esp32Online = true` and updates `/system/lastUpdate` every 1–2 seconds using `Firebase.RTDB.setTimestamp(&fbdo, "/system/lastUpdate")` (recommended — provides exact Unix epoch ms for instant offline detection) or `millis()`.
- On dashboard sign-in, if `lastUpdate` is a Unix epoch older than 30 s — or a non-epoch `millis()` counter that does not advance within 3.5 s — the UI transitions directly to **Offline** instead of falsely flashing **Online** for an unplugged ESP32.
- During active sessions: `< 10 s` = **Online**, `10–30 s` = **Stale** (shows `Updated Xs ago`), `> 30 s` = **Offline**.

### Web Dashboard (`Web/aqualoop`)

Built with **Next.js 16 (App Router)**, **React 19**, **Tailwind CSS v4**, **shadcn/ui**, **Motion**, and **Firebase Web SDK**:
- **Login Portal (`components/auth/auth-gate.tsx`):** Firebase Email/Password authentication gate matching AquaLoop's dark/light instrument design, with cross-tab **15-minute idle auto-sign-out** (`NEXT_PUBLIC_SESSION_IDLE_MINUTES`) and Sign Out button.
- **6 Operational Views:**
  - `Overview` — Tank 1 & Tank 2 fill gauges + float badges, Cycle monitor, quick summary tiles
  - `Water readings` — pH, TDS, Water temperature, Relative turbidity + 5-minute trend bars
  - `Equipment` — Pump, Inlet valve, Outlet valve, UVA demo light (with permanent non-disinfection note), Physical E-stop status
  - `Alarms` — Severity-sorted Active & Recently Cleared alarms with acknowledgement
  - `Remote requests` — Cycle & Auto/Manual controls, Manual-only equipment requests, client-side advisories & float-switch rejections
  - `Request log` — Last 20 operator requests with timestamps and status (`Pending`, `Accepted`, `Rejected`, `Timeout`)

---

## 8. Calibration & Verification Plan

### Sensor Calibration Targets

| Sensor | Calibration Method | Acceptance Target |
| --- | --- | --- |
| `JSN-SR04T` Ultrasonic (×2) | Compare against 5 known water depths | Within `±10 mm` or `±5%` (or `±0.25 L`) |
| PP Float Switches (×2) | 10 wet/dry activation cycles each | 10/10 correct transitions |
| `YF-S201` Flow Sensor | Compare pulse count to measured collected volume (≥ 2 L) | Volume error within `±10%` |
| Analog pH Probe | 2-point calibration in fresh pH `4.00` & `7.00` buffers | Within `±0.2 pH` after stabilization |
| Analog TDS Sensor | Certified TDS solution with `DS18B20` temperature compensation | Within module tolerance |
| `DS18B20` Temperature | Compare against reference thermometer at 2 temperatures | Within `±1.0 °C` |
| `TSL235R` Optical Cell | Clear water + ≥ 2 repeatable synthetic suspensions (LED-off dark subtraction) | Repeatable monotonic relative index (no NTU claim) |

### System Fault-Injection Tests

- **Safe boot:** Power-cycle 10× — zero actuator glitches during boot.
- **Hardware E-stop:** Actuator 12 V rail removed within `250 ms` while logic stays alive.
- **Dry-run & overflow trips:** Activating Tank 1 low float or Tank 2 high float halts pump immediately and blocks restart.
- **No-flow trip:** Closing flow path stops pump within timeout and latches `NO_FLOW`.
- **Network loss:** Disconnecting Wi-Fi preserves local ESP32 interlocks; dashboard transitions to `Stale` → `Offline` and locks controls.
- **15–30 min supervised wet soak:** Verify zero leaks, stable connectors, and safe driver temperatures.

---

## 9. Bill of Materials & Budget Summary

Planning estimate in **Sri Lankan Rupees (LKR)** (Tronic.lk / Alphatronic checks & local estimates, November 2026; see `outputs/AquaLoop_Complete_Project_Proposal.md` §18 for full item-by-item breakdown):

| Subsystem | Key Items | Est. Subtotal (LKR) |
| --- | --- | ---: |
| Sensors | 2× JSN-SR04T, 2× PP floats, YF-S201, pH probe kit, TDS module, TSL235R + 860 nm IR, DS18B20 | 15,140 |
| Actuators & UVA Demo | 2× 12 V NC valves, 12 V 600 L/h pump, 3× 5 mm 395–400 nm UVA LEDs + opaque cell | 3,710 |
| Controller & Power | ESP32 DevKit, ADS1115, 4× D4184 MOSFET drivers, 12 V 5 A SMPS, LM2596S buck, E-stop, fuses, wiring | 5,540 |
| Tanks, Filtration & Plumbing | 2× lidded tanks, mesh strainer, 5 µm sediment & carbon housings/cartridges, hoses/fittings, raised enclosure | 16,250 |
| Calibration & Consumables | pH 4/7 buffers, synthetic test materials | 3,000 |
| **Estimated Base Cost** | | **43,640** |
| **15% Contingency** | Price changes, fittings, spares | **6,546** |
| **Planned Project Budget** | *(Excludes delivery, tools & laptop)* | **50,186** |

---

## 10. Team Roles & 10-Week Timeline

### Four-Person Team Ownership (One Shared ESP32)

| Member | Owned Subsystem | Key Deliverables |
| --- | --- | --- |
| **Member 1** | Tank Monitoring & Inlet Control | Both ultrasonic sensors, both float switches, NC inlet valve, level calibration, dry-run/overflow tests |
| **Member 2** | Transfer & Flow Control | 12 V water pump, YF-S201 flow sensor, mechanical filtration path, flow calibration, no-flow tests |
| **Member 3** | Water-Quality Sensing | Custom TSL235R optical cell, pH, TDS, DS18B20 sensors, calibration curves & quality-gate testing |
| **Member 4** | IoT Software & Final Control | ESP32 state-machine integration, MOSFET drivers, UVA demo control, Firebase backend, Next.js dashboard |

### 10-Week Milestone Plan

| Weeks | Phase | Milestones |
| --- | --- | --- |
| **1–2** | Specification & Procurement | Finalize process flow, safety boundary, BOM quotations, and pin plan |
| **3–4** | Mechanical & Electrical Bench | Build two-tank filtration rig, leak test, bench-test ESP32, ADS1115 & MOSFET drivers |
| **5–6** | Subsystem Integration | Integrate intake/transfer/flow controls; build and calibrate pH, TDS, temp & TSL235R |
| **7–8** | Full Local + Cloud Stack | Complete ESP32 state machine, interlocks, UVA demo control, Firebase & Next.js dashboard |
| **9–10** | Testing & Presentation | Fault-injection test matrix, soak testing, demo rehearsal, and final documentation |

---

## 11. Getting Started (Web & ESP32 Setup)

### Prerequisites

- **Node.js** `>= 20`
- **Firebase project** with **Authentication (Email/Password)** and **Realtime Database** enabled
- **Arduino IDE** (or PlatformIO) with the `Firebase_ESP_Client` library (`mobizt/Firebase_ESP_Client`)

### 1. Run the Web Control Panel

```bash
cd Web/aqualoop
npm install
```

Copy `.env.example` to `.env.local` and configure your Firebase project values (never commit `.env.local`):

```env
NEXT_PUBLIC_FIREBASE_API_KEY=<your-firebase-api-key>
NEXT_PUBLIC_FIREBASE_AUTH_DOMAIN=<your-project-id>.firebaseapp.com
NEXT_PUBLIC_FIREBASE_DATABASE_URL=https://<your-project-id>-default-rtdb.<region>.firebasedatabase.app
NEXT_PUBLIC_FIREBASE_PROJECT_ID=<your-project-id>
NEXT_PUBLIC_FIREBASE_STORAGE_BUCKET=<your-project-id>.firebasestorage.app
NEXT_PUBLIC_FIREBASE_MESSAGING_SENDER_ID=<optional-sender-id>
NEXT_PUBLIC_FIREBASE_APP_ID=<optional-app-id>

# Optional: idle auto-sign-out timeout in minutes (default: 15)
NEXT_PUBLIC_SESSION_IDLE_MINUTES=15
```

Start the dashboard:

```bash
npm run dev
```

Visit `http://localhost:3000` and sign in using a provisioned Firebase Auth operator account.

### 2. Web Verification Commands

Run inside `Web/aqualoop`:

```bash
npm run typecheck                           # TypeScript static check
npm run lint                                # ESLint check
npx tsx --test lib/device/device.test.ts    # Monitoring, interlock & float-rule unit tests
npm run build                               # Production Next.js build
```

### 3. Flash ESP32 Firmware

1. Open `v1/v1.ino` in Arduino IDE and install `Firebase_ESP_Client`.
2. Configure your local Wi-Fi SSID/password, Firebase API key, RTDB URL, and dedicated ESP32 Firebase Auth credentials locally (**remove or move secrets to a git-ignored header before committing**).
3. Update `/system/esp32Online` to `true` on connect and send `/system/lastUpdate` every 1–2 s (`Firebase.RTDB.setTimestamp(&fbdo, "/system/lastUpdate")`).
4. Flash to ESP32 and monitor Serial output at `115200` baud.

---

## 12. Firebase Security Checklist

1. **Disable open sign-ups:** In Firebase Console → **Authentication → Settings → User actions**, turn off **Enable create (sign-up)** so only manually created accounts (e.g., one ESP32 device user and one UI operator user) can authenticate.
2. **Enforce UID-scoped RTDB Rules:** Replace `UI_UID` and `ESP_UID` with the actual UIDs from Firebase Authentication → Users:

```json
{
  "rules": {
    ".read": false,
    ".write": false,
    "devices": {
      ".read": "auth.uid === 'UI_UID' || auth.uid === 'ESP_UID'",
      ".write": "auth.uid === 'UI_UID' || auth.uid === 'ESP_UID'"
    },
    "system": {
      ".read": "auth.uid === 'UI_UID' || auth.uid === 'ESP_UID'",
      ".write": "auth.uid === 'UI_UID' || auth.uid === 'ESP_UID'"
    },
    "sensors": {
      ".read": "auth.uid === 'UI_UID' || auth.uid === 'ESP_UID'",
      ".write": "auth.uid === 'ESP_UID'"
    },
    "tanks": {
      ".read": "auth.uid === 'UI_UID' || auth.uid === 'ESP_UID'",
      ".write": "auth.uid === 'ESP_UID'"
    }
  }
}
```

3. **Keep credentials out of Git:** Never commit `.env.local` or Arduino sketches containing Wi-Fi or Firebase passwords. Rotate any credentials that were ever shared or committed.
4. **Restrict the browser API key:** In Google Cloud Console → **APIs & Services → Credentials**, restrict the web API key to your allowed origins (`localhost` + deployed domain) and to Identity Toolkit + Realtime Database APIs.

---

## 13. Pre-Run & Post-Run Checklists

### Pre-Run Safety Checklist

- [ ] Synthetic test water only; disposal container/sink ready
- [ ] Warning labels visible (`SYNTHETIC TEST WATER ONLY` / `NOT POTABLE`)
- [ ] Tanks below maximum working fill lines; catch tray empty and dry
- [ ] Hoses supported, clamps tight, overflow routes directed to containment
- [ ] Electronics enclosure closed with downward cable drip loops; fuses verified
- [ ] Physical E-stop tested before starting wet transfer
- [ ] ESP32 online with live heartbeat; all actuators OFF at idle
- [ ] Operator signed into dashboard; second team member watching hoses and E-stop

### Post-Run Shutdown Checklist

- [ ] Stop cycle and confirm all actuators are OFF
- [ ] Disconnect 12 V actuator supply
- [ ] Drain test water to approved sink/disposal container
- [ ] Rinse tanks, hoses, and removable filter elements; store pH probe properly
- [ ] Dry catch tray and leave tank lids open for air drying
- [ ] Inspect terminals, hoses, and enclosures for moisture or loose fittings

---

## 14. Repository Structure & Documentation

```text
IOT/
├── Web/aqualoop/                                          # Next.js 16 + Firebase real-time dashboard
│   ├── app/                                               # App Router pages & styling
│   ├── components/auth/                                   # Login portal & 15-min idle session gate
│   ├── components/dashboard/                              # Dashboard panels, tank gauges, controls, alarms
│   ├── hooks/use-device.ts                                # Device state reducer & monitoring hook
│   ├── lib/firebase.ts                                    # Firebase Web SDK & Auth helpers
│   ├── lib/device/                                        # RTDB adapter, monitoring rules, thresholds, tests
│   └── docs/MVP.md                                        # Frontend MVP specification
├── v1/v1.ino                                              # ESP32 Firebase RTDB firmware prototype
├── outputs/
│   ├── AquaLoop_Complete_Project_Proposal.md              # Final two-tank complete proposal (29 Nov 2026)
│   ├── AquaLoop_Project_Proposal_IoT_Only.md              # IoT-focused proposal & module BOM
│   ├── AquaLoop_Project_Proposal.md                       # Concise project proposal & PDF
│   ├── AquaLoop_Smart_IoT_Greywater_Recycling_Station.md  # Extended v1.1 engineering design & checklists
│   ├── AquaLoop_Full_Project_Cost_Estimate.docx           # Full project cost estimate sheet
│   └── AquaLoop_Two_Tank_System_Diagram_v3.png            # Two-tank system architecture diagram
└── README.md
```

---

## 15. Known Limitations & Future Work

### Known Limitations

- **Relative turbidity only:** The TSL235R + 860 nm optical cell is uncalibrated for certified NTU and exhibits temperature drift above 700 nm without temperature-range calibration.
- **No automatic rejection valve:** With two NC valves (inlet + outlet), out-of-band water stays locked inside Tank 2 for manual draining.
- **Client-side idle timeout:** The 15-minute dashboard session timeout is a UX convenience; real access control relies on Firebase Auth + RTDB security rules.
- **No microbial or chemical certification:** Process sensors cannot detect pathogens, heavy metals, or detergent toxicity.

### Future Enhancements

- Add a third diverter valve for automatic recirculation/rejection.
- Add differential filter-pressure sensing to monitor cartridge fouling.
- Upgrade to isolated industrial water-quality transmitters with traceable calibration.
- Introduce a dedicated local MQTT broker + gateway (e.g., Raspberry Pi) with persisted run history and CSV export.
- Any future disinfection or real-reuse study requires qualified engineering design, validated UV-C/treatment reactors, laboratory microbial testing, and regulatory approval.

---

## 16. References

- **ams OSRAM** — *TSL235R Light-to-Frequency Converter Datasheet*
- **Espressif Systems** — *ESP32 Series Datasheet & ESP-IDF GPIO Programming Guide*
- **Texas Instruments** — *ADS1115 16-Bit I2C ADC Datasheet*
- **Analog Devices** — *DS18B20 Programmable Resolution 1-Wire Digital Thermometer Datasheet*
- **Google Firebase** — *Firebase Authentication & Realtime Database Security Rules Documentation*
- **WHO** — *Guidelines for the Safe Use of Wastewater, Excreta and Greywater*
- **FAO** — *Water Quality for Agriculture*
- **EPA Victoria** — *Reuse Greywater Safely*
