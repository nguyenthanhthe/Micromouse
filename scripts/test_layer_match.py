import re, math

# Test layer match
pad_layers = '"*.Cu" "*.Mask"'
s_layer = 'F.Cu'

print("Old check:", s_layer in pad_layers or ('F.Cu' in pad_layers and 'B.Cu' in pad_layers))
print("New check:", ('*.Cu' in pad_layers) or (s_layer in pad_layers))
