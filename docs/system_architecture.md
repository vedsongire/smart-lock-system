## System Architecture

The Smart Lock System is a multi-factor access control system combining hardware sensors and software intelligence.

### Main Components
- ESP32 microcontroller (core controller)
- Firebase Realtime Database (remote state & alerts)
- Flask backend (face recognition verification)
- Web-based frontend (camera UI)
- Solenoid lock (physical locking mechanism)

### High-Level Flow
1. User attempts access (keypad / fingerprint / face)
2. Verification is performed locally or via backend
3. ESP32 triggers solenoid lock
4. System state and alerts are synced to Firebase
