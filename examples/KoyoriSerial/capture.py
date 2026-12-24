#!/usr/bin/env python3
"""Send Japanese text to KoyoriSerial, report timings and save the speech.
Usage: capture.py PORT [--wav-dir DIR] [TEXT ...]   (needs pyserial)
Generated speech is subject to the Koyori voice terms; do not redistribute it
as sound material."""
import argparse, pathlib, struct, sys, time, wave
import serial

TEXTS = ['こんにちは、今日は良い天気です。', '温度上昇を検知しました。',
         '12月24日、午後7時30分に東京駅で待ち合わせです。', '室温は25.5度、湿度は60%です。',
         '本日のご利用ありがとうございます。', 'ESP32で日本語を読み上げます。',
         '3本の傘と6本のペンで、合計1,234円です。',
         'この施設では安全性を確保するため室内の温度が設定値を超えた場合には自動的に警報を出し利用者に適切な対応をお願いする仕組みが導入されています']
p = argparse.ArgumentParser()
p.add_argument('port'); p.add_argument('text', nargs='*'); p.add_argument('--wav-dir', type=pathlib.Path)
a = p.parse_args()
port = serial.Serial(a.port, 115200, timeout=20)
time.sleep(3)
port.write(b'\n')          # a USB-UART bridge may have sent noise on opening
time.sleep(1)
port.reset_input_buffer()

def ask(command):
    port.write(command.encode() + b'\n')
    rows = []
    while True:
        raw = port.readline()
        if not raw: sys.exit('timeout')
        row = raw.decode('utf-8', 'replace').rstrip().split('\t')
        if row[0] in 'KCPM' or row[0] == 'END': rows.append(row)
        if row[0] == 'END': return rows

port.write(b'PCM 0\n')
failed = audio = spent = 0
for i, text in enumerate(a.text or TEXTS):
    rows = ask(text)                                    # timing without USB traffic
    print(text)
    for r in rows:
        if r[0] == 'K': print(f'  kana {int(r[2])/1000:.1f} ms: {r[3]}')
        if r[0] == 'C':
            seconds = int(r[6]) / 24000
            audio += seconds; spent += (int(r[3]) + int(r[5])) / 1e6
            print(f'  {r[2]} phones, prepare {int(r[3])/1000:.0f} ms, first PCM {int(r[4])/1000:.0f} ms, '
                  f'synthesis {int(r[5])/1000:.0f} ms for {seconds:.2f} s: {r[7]}')
    failed += rows[-1][1] != 'ok' or any(r[0] == 'C' and r[1] != '1' for r in rows)
    if rows[-1][1] != 'ok': print('  FAILED', rows[-1][1])
    if a.wav_dir:
        a.wav_dir.mkdir(parents=True, exist_ok=True)
        port.write(b'PCM 1\n')
        pcm = b''.join(struct.pack(f'>{len(r[1])//4}H', *(int(r[1][k:k+4], 16) for k in range(0, len(r[1]), 4)))
                       for r in ask(text) if r[0] == 'P')
        port.write(b'PCM 0\n')
        swapped = bytearray(pcm); swapped[0::2], swapped[1::2] = pcm[1::2], pcm[0::2]
        with wave.open(str(a.wav_dir / f'{i:02}.wav'), 'wb') as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(24000); w.writeframes(bytes(swapped))
m = ask('MEM')[0]
print(f'workspace {m[1]} B, internal heap free {m[2]} B, minimum {m[3]} B, PSRAM {m[4]} B')
if spent: print(f'speech {audio:.1f} s in {spent:.1f} s = {audio/spent:.2f}x real time, {failed} failed')
sys.exit(bool(failed))
