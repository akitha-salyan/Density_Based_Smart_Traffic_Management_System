from flask import Flask, render_template, jsonify, request
import serial
import threading

app = Flask(__name__)

# Verify COM port
try:
    ser = serial.Serial('COM4', 9600, timeout=1)
except Exception as e:
    ser = None
    print(f"Serial Connection Error: {e}")

latest_data = {"lane": 1, "state": "GREEN", "densities": ["0","0","0","0"]}

def read_serial():
    global latest_data
    while ser and ser.is_open:
        try:
            line = ser.readline().decode('utf-8').strip()
            if "L:" in line:
                parts = line.split('|')
                latest_data["lane"] = int(parts[0].split(':')[1])
                latest_data["state"] = parts[1].split(':')[1]
                latest_data["densities"] = [parts[2].split(':')[1], parts[3].split(':')[1], 
                                            parts[4].split(':')[1], parts[5].split(':')[1]]
        except:
            pass

threading.Thread(target=read_serial, daemon=True).start()

@app.route('/')
def index():
    return render_template('index.html')

@app.route('/data')
def get_data():
    return jsonify(latest_data)

@app.route('/override', methods=['POST'])
def override():
    lane = request.json.get('lane')
    if ser:
        ser.write(str(lane).encode())
        return jsonify({"status": "Success"})
    return jsonify({"status": "Fail"})

if __name__ == '__main__':
    app.run(host='0.0.0.0', port=5000)