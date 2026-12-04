import math
import queue
import threading
import tkinter as tk
from tkinter import messagebox, ttk

import serial

BAUD = 115200
MAX_CM = 300.0


class RadarApp:
    def __init__(self, root):
        self.root = root
        self.root.title("SonarStep | Radar UART")
        self.root.geometry("900x650")
        self.events = queue.Queue()
        self.stop_event = threading.Event()
        self.ser = None
        self.reader = None
        self.points = []
        self.angle = None
        self.distance = None
        self.temperature = None
        self.t_ms = None
        self._ui()
        self.root.after(40, self._process_events)
        self.root.protocol("WM_DELETE_WINDOW", self.close)

    def _ui(self):
        top = ttk.Frame(self.root, padding=8)
        top.pack(fill="x")
        ttk.Label(top, text="Puerto COM:").pack(side="left")
        self.port = tk.StringVar(value="COM12")
        ttk.Entry(top, textvariable=self.port, width=12).pack(side="left", padx=6)
        self.button = ttk.Button(top, text="Conectar", command=self.toggle_connection)
        self.button.pack(side="left")
        self.status = tk.StringVar(value="Desconectado · 115200 baudios")
        ttk.Label(top, textvariable=self.status).pack(side="left", padx=12)
        self.readout = tk.StringVar(value="Ángulo: --°    Distancia: ---    Temperatura: --")
        ttk.Label(self.root, textvariable=self.readout, font=("Segoe UI", 12, "bold"), padding=8).pack(fill="x")
        self.canvas = tk.Canvas(self.root, bg="#07111f", highlightthickness=0)
        self.canvas.pack(fill="both", expand=True, padx=8, pady=(0, 8))
        self.canvas.bind("<Configure>", lambda _e: self.draw())
        self.draw()

    def toggle_connection(self):
        if self.ser:
            self._disconnect()
            return
        port = self.port.get().strip()
        if not port:
            messagebox.showerror("UART", "Escribe el puerto COM, por ejemplo COM12.")
            return
        try:
            self.ser = serial.Serial(port, BAUD, timeout=0.2)
        except serial.SerialException as exc:
            messagebox.showerror("No se pudo abrir el puerto", str(exc))
            self.ser = None
            return
        self.stop_event.clear()
        self.reader = threading.Thread(target=self._read_serial, daemon=True)
        self.reader.start()
        self.button.configure(text="Desconectar")
        self.status.set(f"Conectado a {port} · {BAUD} baudios")

    def _read_serial(self):
        while not self.stop_event.is_set() and self.ser:
            try:
                raw = self.ser.readline()
                if raw:
                    line = raw.decode("utf-8", errors="replace").strip()
                    self.events.put(line)
            except (serial.SerialException, OSError) as exc:
                self.events.put(("error", str(exc)))
                break

    def _disconnect(self):
        self.stop_event.set()
        if self.ser:
            try:
                self.ser.close()
            except serial.SerialException:
                pass
        self.ser = None
        self.button.configure(text="Conectar")
        self.status.set("Desconectado · 115200 baudios")

    def _process_events(self):
        while True:
            try:
                event = self.events.get_nowait()
            except queue.Empty:
                break
            if isinstance(event, tuple) and event[0] == "error":
                self._disconnect()
                messagebox.showerror("Error UART", event[1])
                continue
            self._parse_line(event)
        self.root.after(40, self._process_events)

    def _parse_line(self, line):
        fields = line.split(",")
        if len(fields) != 5 or fields[0].strip() != "D":
            return  # Ignora bienvenida, ACK y mensajes que no sean telemetría CSV.
        try:
            t_ms = int(fields[1])
            angle = float(fields[2])
            if not 0.0 <= angle <= 180.0:
                return
            temp = float(fields[4])
            dist_text = fields[3].strip()
            distance = None if dist_text == "---" else float(dist_text)
            if distance is not None and distance < 0:
                return
        except ValueError:
            return

        self.t_ms, self.angle, self.distance, self.temperature = t_ms, angle, distance, temp
        if distance is not None:
            self.points.append((angle, min(distance, MAX_CM)))
            self.points = self.points[-500:]
            dist_label = f"{distance:.1f} cm"
        else:
            dist_label = "sin eco (---)"
        self.readout.set(f"Ángulo: {angle:.1f}°    Distancia: {dist_label}    Temperatura: {temp:.1f} °C")
        self.draw()

    def draw(self):
        c = self.canvas
        c.delete("all")
        w, h = max(c.winfo_width(), 100), max(c.winfo_height(), 100)
        cx, cy = w / 2, h - 42
        radius = min(w * 0.46, h - 78)
        if radius <= 10:
            return
        c.create_text(cx, 18, text="RADAR HC-SR04 · 0°–180°", fill="#d8e7f7", font=("Segoe UI", 13, "bold"))
        for cm in range(50, int(MAX_CM) + 1, 50):
            r = radius * cm / MAX_CM
            c.create_arc(cx-r, cy-r, cx+r, cy+r, start=0, extent=180, style="arc", outline="#244b5c", width=1)
            c.create_text(cx + r + 4, cy - 3, text=f"{cm}", fill="#83a5b7", anchor="w", font=("Segoe UI", 8))
        c.create_line(cx-radius, cy, cx+radius, cy, fill="#54a48f")
        for deg in range(0, 181, 30):
            a = math.radians(deg)
            x, y = cx + radius*math.cos(a), cy - radius*math.sin(a)
            c.create_line(cx, cy, x, y, fill="#163747")
            c.create_text(cx+(radius+18)*math.cos(a), cy-(radius+18)*math.sin(a), text=f"{deg}°", fill="#c5d5e2", font=("Segoe UI", 9))
        for angle, dist in self.points:
            a = math.radians(angle)
            r = radius * min(dist, MAX_CM) / MAX_CM
            x, y = cx+r*math.cos(a), cy-r*math.sin(a)
            c.create_oval(x-4, y-4, x+4, y+4, fill="#ffb547", outline="")
        if self.angle is not None:
            a = math.radians(self.angle)
            x, y = cx+radius*math.cos(a), cy-radius*math.sin(a)
            c.create_line(cx, cy, x, y, fill="#52e0b5", width=2)
            c.create_oval(cx-5, cy-5, cx+5, cy+5, fill="#52e0b5", outline="")

    def close(self):
        self._disconnect()
        self.root.destroy()


if __name__ == "__main__":
    window = tk.Tk()
    RadarApp(window)
    window.mainloop()