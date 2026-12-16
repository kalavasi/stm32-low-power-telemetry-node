import serial
import serial.tools.list_ports
import struct
import time

# Σταθερές πρωτοκόλλου (ίδιες με το telemetry_proto.c)
FRAME_SIZE = 16
SOF_EXPECTED = 0xAA55
# Format: < (Little Endian), H (uint16), I (uint32), h (int16), H (uint16), I (uint32), H (uint16)
FRAME_FORMAT = "<HIhHIH"

# Παράμετροι υπολογισμού μπαταρίας (π.χ. CR2032 220mAh)
SLEEP_INTERVAL_S = 10.0
ACTIVE_CURRENT_MA = 25.0   # ~25 mA στα 100 MHz
SLEEP_CURRENT_MA = 0.11    # ~110 uA σε STOP mode
BATTERY_CAPACITY_MAH = 220.0

def calc_crc16(data: bytes) -> int:
    """Ο ίδιος ακριβώς αλγόριθμος CRC-16 με τον STM32."""
    crc = 0xFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 0x0001:
                crc = (crc >> 1) ^ 0xA001
            else:
                crc >>= 1
    return crc

def find_nucleo_port():
    """Βρίσκει αυτόματα τη θύρα COM του ST-Link Virtual COM Port."""
    ports = serial.tools.list_ports.comports()
    for p in ports:
        if "STLink" in p.description or "STMicroelectronics" in p.description:
            return p.device
    return None

def main():
    port = find_nucleo_port()
    if not port:
        print("Δεν βρέθηκε STM32 Nucleo! Έλεγξε το καλώδιο USB.")
        port = input("Δώσε χειροκίνητα τη θύρα (π.χ. COM3): ").strip()

    print(f"Σύνδεση στη θύρα {port} @ 115200 baud... (Πάτα Ctrl+C για έξοδο)\n")

    with serial.Serial(port, baudrate=115200, timeout=1.0) as ser:
        buffer = bytearray()

        while True:
            # Διαβάζουμε ό,τι bytes έχουν φτάσει στο serial port
            chunk = ser.read(ser.in_waiting or 1)
            if not chunk:
                continue
            buffer.extend(chunk)

            # Ψάχνουμε για έγκυρο πακέτο 16 bytes
            while len(buffer) >= FRAME_SIZE:
                # Ελέγχουμε αν τα πρώτα 2 bytes είναι το Start of Frame (0xAA55 σε little-endian -> 0x55, 0xAA)
                sof = struct.unpack("<H", buffer[:2])[0]
                if sof != SOF_EXPECTED:
                    # Αν δεν είναι αρχή πακέτου, πετάμε 1 byte και ξαναψάχνουμε (resync)
                    buffer.pop(0)
                    continue

                # Απομονώνουμε τα 16 bytes του πακέτου
                frame_bytes = bytes(buffer[:FRAME_SIZE])
                del buffer[:FRAME_SIZE]

                # Επαλήθευση CRC-16 (στα πρώτα 14 bytes έναντι των 2 τελευταίων)
                received_crc = struct.unpack("<H", frame_bytes[-2:])[0]
                computed_crc = calc_crc16(frame_bytes[:-2])

                if received_crc != computed_crc:
                    print(f"[CRC ERROR] Αναμενόταν {hex(computed_crc)}, ελήφθη {hex(received_crc)}")
                    continue

                # Αποσυσκευασία (Unpack) των πεδίων
                _, wakeup_id, temp_x100, vdda_mv, active_us, _ = struct.unpack(FRAME_FORMAT, frame_bytes)
                temp_c = temp_x100 / 100.0
                vdda_v = vdda_mv / 1000.0

                # Υπολογισμός Energy Profiling & Διάρκειας Μπαταρίας
                active_s = active_us / 1_000_000.0
                duty_cycle = (active_s / SLEEP_INTERVAL_S) * 100.0
                avg_current_ma = (active_s * ACTIVE_CURRENT_MA + (SLEEP_INTERVAL_S - active_s) * SLEEP_CURRENT_MA) / SLEEP_INTERVAL_S
                battery_days = (BATTERY_CAPACITY_MAH / avg_current_ma) / 24.0

                print(f"[{time.strftime('%H:%M:%S')}] Wakeup #{wakeup_id:03d} | "
                      f"Temp: {temp_c:5.2f} °C | Vdda: {vdda_v:.3f} V | "
                      f"Active: {active_us} us (Duty: {duty_cycle:.4f}%) | "
                      f"Est. CR2032: {battery_days:.1f} days")

if __name__ == "__main__":
    main()