"""Cấu hình trung tâm của Micromouse Control Hub (sửa ở đây, không sửa code)."""

# ---- BLE: module AT-09/HM-10 cắm ở header J10 (USART1, 9600) ----
BLE_MAC = "00:35:FF:19:73:FE"          # địa chỉ của module trên xe (BT05 / HM-10)
BLE_DEVICE_NAME = "UET-Team16"          # tên nhận diện độc quyền của xe
BLE_NAME_HINTS = ("UET-Team16",)        # quét theo tên độc nhất, loại bỏ hoàn toàn rủi ro bắt nhầm module đội khác
SERVICE_UUID = "ffe0"                  # 0xFFE0 chuẩn HM-10 (chuỗi ngắn, Bleak tự chuẩn hoá)
CHAR_UUID = "ffe1"                     # 0xFFE1: write + notify
# Các cặp UUID thay thế của firmware clone AT-09 (thử lần lượt khi connect)
CHAR_FALLBACKS = ("ffe1", "fff1", "ae01", "ae10", "2af1")
BLE_CONNECT_TIMEOUT = 10.0

# ---- Tốc độ luồng ----
DOWNLINK_HZ = 30                       # 33.3 ms / khung lệnh 8 byte
UPLINK_TIMEOUT_MS = 1500               # quá lâu không có telemetry -> coi là mất liên kết
HEARTBEAT_IDLE = True                  # vẫn gửi DRIVE 0,0 khi nhàn rỗi (nuôi failsafe 500 ms)

# ---- Tự kết nối lại: Exponential Backoff (giây) ----
# MAX >= 3 s: retry dồn dập (< 1 s) làm wedge module BLE clone (HM-10)
# sau vài chục lần connect — nó ngừng trả GATT table đến khi power-cycle.
BACKOFF_BASE_S = 0.5
BACKOFF_FACTOR = 1.6
BACKOFF_MAX_S = 4.0

# ---- Failsafe (đối xứng với BINLINK_FAILSAFE_MS trong firmware) ----
FAILSAFE_MS = 500

# ---- Local Socket Server cho CLI / AI Agent ----
IPC_HOST = "127.0.0.1"
IPC_PORT = 7742
IPC_TIMEOUT_S = 5.0

# ---- Giới hạn an toàn cho lệnh drive của Agent ----
AGENT_MAX_DURATION_S = 5.0             # mỗi lệnh drive tối đa 5 s, hết giờ tự phanh

# ---- Tay cầm ----
XBOX_DEADZONE = 0.15                   # 15 % vùng chết tròn trên cần analog
XBOX_TRIGGER_DZ = 0.03
XBOX_POLL_HZ = 60

# ---- Mặc định bảng tinh chỉnh ----
DEFAULT_SPEED_LIMIT = 70               # % (0..100)
DEFAULT_STEER_EXPO = 1.8               # mũ độ nhạy lái (1 = tuyến tính)
