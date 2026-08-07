import sys
import os
import time
import struct
import serial

SERIAL_PORT = '/dev/pts/5'  
BAUD_RATE = 115200

KERNEL_PATH = 'kernel/build/kernel.bin'  

def send_kernel():
    if not os.path.exists(KERNEL_PATH):
        print(f"[ERROR] 找不到 Kernel 檔案: {KERNEL_PATH}")
        sys.exit(1)

    with open(KERNEL_PATH, 'rb') as f:
        kernel_data = f.read()

    kernel_size = len(kernel_data)
    print(f"[*] 成功讀取 Kernel 檔案，大小: {kernel_size} Bytes")

    # '<II' 代表：
    #   '<' : Little-Endian 
    #   'I' : uint32_t (4 Bytes, 0x544F4F42 即 ASCII "BOOT")
    #   'I' : uint32_t (4 Bytes, Kernel 的實際長度)
    header = struct.pack('<II', 0x544F4F42, kernel_size)

    try:
        print(f"[*] 正在開啟 UART 裝置: {SERIAL_PORT} ...")
     
        ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=1)
        
        ser.reset_input_buffer()
        ser.reset_output_buffer()

        print("[*] 正在傳送 Header (Magic: 'BOOT', Size)...")
        ser.write(header)
        ser.flush()
        
        time.sleep(0.05) 

        print(f"[*] 正在傳送 Kernel Binary ({kernel_size} Bytes)...")
        ser.write(kernel_data)
        ser.flush()

        print("[+] 傳送完成！")
        try:
            while True:
                if ser.in_waiting > 0:
                    data = ser.read(ser.in_waiting)
                    print(data.decode('utf-8', errors='ignore'), end='', flush=True)
                time.sleep(0.01)
        except KeyboardInterrupt:
            print("\n[*] 結束監聽。")
            ser.close()

    except serial.SerialException as e:
        print(f"[ERROR] 開啟或寫入 Serial 失敗: {e}")
    except Exception as e:
        print(f"[ERROR] 發生未知錯誤: {e}")

if __name__ == '__main__':
    send_kernel()