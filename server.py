from flask import Flask, request, jsonify, render_template
from datetime import datetime

app = Flask(__name__)
readings = []

@app.route('/data', methods=['POST'])
def receive():
    data = request.json
    data['time'] = datetime.now().strftime('%H:%M:%S')
    readings.append(data)
    print(f"[{data['time']}] {data['distance']} см | движение={data['changed']}", flush=True)
    return jsonify({"ok": True})

@app.route('/api/readings')
def api_readings():
    return jsonify(readings[-100:])

@app.route('/')
def index():
    return render_template('index.html')

if __name__ == '__main__':
    import os
    port = int(os.environ.get('PORT', 5000))
    app.run(host='0.0.0.0', port=port)