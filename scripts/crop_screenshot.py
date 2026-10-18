from PIL import Image

im = Image.open('C:/Users/Admin/.gemini/antigravity/brain/be1425a9-4f4c-49cf-bc66-48de37791bb6/.user_uploaded/media_1792090414645_5cc4d76c.png')
w, h = im.size
print(f"Image size: {w}x{h}")

# Crop region around bottom right (Right motor ear and STM32 pins B7..3.3)
crop_right = im.crop((int(w * 0.4), int(h * 0.4), w, h))
crop_right.save('C:/Users/Admin/.gemini/antigravity/brain/be1425a9-4f4c-49cf-bc66-48de37791bb6/crop_right_motor.png')

# Crop region around left motor
crop_left = im.crop((0, 0, int(w * 0.5), int(h * 0.6)))
crop_left.save('C:/Users/Admin/.gemini/antigravity/brain/be1425a9-4f4c-49cf-bc66-48de37791bb6/crop_left_motor.png')

print("Saved crop_right_motor.png and crop_left_motor.png")
