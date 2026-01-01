# Smart Lock System 🔐

A multi-factor smart lock system that combines hardware security with software intelligence using ESP32, Firebase, and face recognition.

## Features
- Keypad-based password authentication
- Fingerprint-based access control
- Face recognition using camera and ML
- Remote unlock via Firebase
- Gas and vibration alerts for safety

## System Overview
The system uses an ESP32 microcontroller as the core controller.  
Authentication can be performed locally (keypad, fingerprint) or via face recognition through a Flask backend.  
Firebase is used for remote control and alert synchronization.

## Tech Stack
- ESP32 / Arduino
- Firebase Realtime Database
- Python (Flask)
- Face Recognition (ML)
- HTML, JavaScript

## Project Structure
smart_lock_system/
├── firmware/ # ESP32 firmware
├── backend/ # Flask face recognition backend
├── frontend/ # Web-based face verification UI
├── hardware/ # Hardware components & wiring notes
├── docs/ # Architecture and security documentation


## Status
Prototype-level system with end-to-end functionality demonstrated.
