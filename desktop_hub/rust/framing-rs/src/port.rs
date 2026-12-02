//! The Rust port of `core/framing.py`.
//!
//! Ported functions: `crc8`, `build_command`, `pid_bytes`.

#![forbid(unsafe_code)]

const CMD_DRIVE: i64 = 1;
const KP_SCALE: f64 = 0.005;
const KI_SCALE: f64 = 0.05;
const KD_SCALE: f64 = 0.005;

/// Port of `crc8` (`core/framing.py:55`).
///
/// `crc` defaults to `0` in the source.
pub fn crc8(data: Vec<u8>, mut crc: i64) -> Result<i64, String> {
    for b in data {
        crc ^= i64::from(b);
        for _ in 0..8 {
            crc = if (crc & 0x80) != 0 {
                ((crc << 1) ^ 0x07) & 0xFF
            } else {
                (crc << 1) & 0xFF
            };
        }
    }
    Ok(crc)
}

/// Port of `build_command` (`core/framing.py:68`).
pub fn build_command(
    cmd: i64,
    speed_l: i64,
    speed_r: i64,
    flags: i64,
    seq: i64,
) -> Result<Vec<u8>, String> {
    if !(0..=255).contains(&cmd) {
        return Err("ValueError: bytes must be in range(0, 256)".to_string());
    }
    let (mut sl, mut sr) = (speed_l, speed_r);
    if cmd == CMD_DRIVE {
        sl = sl.clamp(-100, 100);
        sr = sr.clamp(-100, 100);
    }
    let body = vec![
        cmd as u8,
        (sl & 0xFF) as u8,
        (sr & 0xFF) as u8,
        (flags & 0xFF) as u8,
        (seq & 0xFF) as u8,
    ];
    let c = crc8(body.clone(), 0)? as u8;
    let mut frame = Vec::with_capacity(8);
    frame.push(0xAA);
    frame.push(0x55);
    frame.extend_from_slice(&body);
    frame.push(c);
    Ok(frame)
}

fn round_clamp_u8(val: f64) -> Result<i64, String> {
    if val.is_nan() {
        return Err("ValueError: cannot convert float NaN to integer".to_string());
    }
    if val.is_infinite() {
        return Err("OverflowError: cannot convert float infinity to integer".to_string());
    }
    let r = val.round_ties_even();
    Ok(r.clamp(0.0, 255.0) as i64)
}

/// Port of `pid_bytes` (`core/framing.py:79`).
pub fn pid_bytes(kp: f64, ki: f64, kd: f64) -> Result<serde_json::Value, String> {
    let rp = round_clamp_u8(kp / KP_SCALE)?;
    let ri = round_clamp_u8(ki / KI_SCALE)?;
    let rd = round_clamp_u8(kd / KD_SCALE)?;
    Ok(serde_json::json!({"$tuple": [rp, ri, rd]}))
}
