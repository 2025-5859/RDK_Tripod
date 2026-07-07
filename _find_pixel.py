# -*- coding: gbk -*-
with open(r'd:\blazer\blazer_new_FOC\Projects\Blazer_FOC_Tripod\src\main.c', 'rb') as f:
    lines = f.readlines()

# Find the pixel tracking block comment
for i, line in enumerate(lines):
    try:
        text = line.decode('gbk')
        if '像素误差环始终接管外环控制' in text:
            print(f'Found at line {i}')
            print(f'  prev: {lines[i-1].decode("gbk").rstrip()}')
            print(f'  curr: {line.decode("gbk").rstrip()}')
            # Insert after the IMU closing bracket
            # Find imu_pitch line
            break
    except:
        pass

# Find imu_pitch assignment
for i, line in enumerate(lines):
    if b'imu_pitch = imu_att.pitch;' in line:
        print(f'imu_pitch at line {i}')
        next_line = lines[i+1] if i+1 < len(lines) else b''
        after = lines[i+2] if i+2 < len(lines) else b''
        print(f'  +1: {next_line.decode("gbk").rstrip()}')
        print(f'  +2: {after.decode("gbk").rstrip()}')
        break
