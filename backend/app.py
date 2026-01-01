from flask import Flask, request, jsonify
from flask_cors import CORS
import face_recognition
import os
import requests   # <-- for ESP32 unlock request

app = Flask(__name__)
CORS(app)

# =========================
# ESP32 Smart Lock Settings
# =========================
import os
ESP32_IP = os.getenv("ESP32_IP")  # <-- ESP32 IP from Serial Monitor
ESP32_UNLOCK_URL = f"{ESP32_IP}/unlock"

# =========================
# Load all registered faces
# =========================
REGISTERED_DIR = "registered_faces"
registered_encodings = []
registered_names = []

print("[INFO] Loading registered team members...")
for filename in os.listdir(REGISTERED_DIR):
    if filename.lower().endswith((".jpg", ".jpeg", ".png")):
        path = os.path.join(REGISTERED_DIR, filename)
        image = face_recognition.load_image_file(path)
        enc = face_recognition.face_encodings(image)
        if len(enc) > 0:
            registered_encodings.append(enc[0])
            registered_names.append(os.path.splitext(filename)[0])
            print(f"✅ Loaded {filename}")
        else:
            print(f"⚠ No face found in {filename}")

print(f"[INFO] Total registered members: {len(registered_encodings)}")

# =========================
# API Routes
# =========================
@app.route("/")
def home():
    return jsonify({"status": "Backend running ✅"})

@app.route("/verify", methods=["POST"])
def verify():
    if "snapshot" not in request.files:
        return jsonify({"error": "No file uploaded", "success": False}), 400

    file = request.files["snapshot"]
    img = face_recognition.load_image_file(file)
    encodings = face_recognition.face_encodings(img)

    if len(encodings) == 0:
        return jsonify({"error": "No face detected", "success": False}), 400

    match_results = face_recognition.compare_faces(registered_encodings, encodings[0])
    if True in match_results:
        idx = match_results.index(True)
        member_name = registered_names[idx]

        # ✅ Send unlock command to ESP32
        try:
            res = requests.get(ESP32_UNLOCK_URL, timeout=3)
            if res.status_code == 200:
                return jsonify({"success": True, "member": member_name, "action": "unlocked"})
            else:
                return jsonify({"success": True, "member": member_name, "action": "unlock_failed"})
        except Exception as e:
            return jsonify({"success": True, "member": member_name, "action": f"ESP32 error: {str(e)}"})

    else:
        return jsonify({"success": False, "error": "Face not recognized"})

if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000, debug=True)