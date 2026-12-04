use std::env;
use std::hint::black_box;
use std::process;
use std::time::Instant;

// ---- Protocol constants (bit-exact with firmware/xe/bluetooth.c & desktop_hub/core/framing.py) ----

pub const DN_SYNC: [u8; 2] = [0xAA, 0x55];
pub const DN_LEN: usize = 8;

pub const UP_SYNC: [u8; 2] = [0x55, 0xAA];
pub const UP_LEN: usize = 20;

pub const LINE_SYNC: [u8; 2] = [0x55, 0xAB];
pub const LINE_LEN: usize = 10;

pub const ENC_SCALE: i32 = 4;
pub const HM10_MTU: usize = 20;

// Downlink commands
pub const CMD_DRIVE: u8 = 0x01;
pub const CMD_BRAKE: u8 = 0x02;
pub const CMD_SET_SPEED: u8 = 0x03;
pub const CMD_CALIB_IMU: u8 = 0x04;
pub const CMD_SET_PID: u8 = 0x05;
pub const CMD_MODE: u8 = 0x06;

// MODE requests (SL byte of CMD_MODE)
pub const MODE_RUN: u8 = 1;
pub const MODE_ARM: u8 = 2;
pub const MODE_MANUAL: u8 = 3;
pub const MODE_RESUME: u8 = 4;
pub const MODE_CAL_GYRO: u8 = 5;
pub const ACK_REFUSED: u8 = 0x80;

// Downlink DRIVE flags
pub const FLAG_TURBO: u8 = 0x01;
pub const FLAG_AUTO: u8 = 0x02;
pub const FLAG_REV: u8 = 0x04;

// Uplink STATUS bits
pub const ST_FAILSAFE: u8 = 0x01;
pub const ST_LINK: u8 = 0x02;
pub const ST_AUTO: u8 = 0x04;
pub const ST_VBAT_LOW: u8 = 0x08;
pub const ST_BTN_SW3: u8 = 0x80;

pub const FSM_STATES: [&str; 7] = [
    "ARMED",
    "START_DELAY",
    "RUN",
    "RECOVERY",
    "FINISHED",
    "MANUAL",
    "CALIBRATE",
];

// Companion 10B line-sensor flags
pub const LINE_LEFT_TAPE: u8 = 0x01;
pub const LINE_RIGHT_TAPE: u8 = 0x02;
pub const LINE_GUARD_ARMED: u8 = 0x04;
pub const LINE_GUARD_ACTIVE: u8 = 0x08;
pub const LINE_RIGHT_OFF: u8 = 0x10;

// SET_PID quantisation scales
pub const KP_SCALE: f32 = 0.005;
pub const KI_SCALE: f32 = 0.05;
pub const KD_SCALE: f32 = 0.005;

// ---- CRC-8/ATM-CCITT (poly 0x07, init 0x00) ----

const CRC8_TABLE: [u8; 256] = {
    let mut table = [0u8; 256];
    let mut i = 0usize;
    while i < 256 {
        let mut crc = i as u8;
        let mut bit = 0;
        while bit < 8 {
            if (crc & 0x80) != 0 {
                crc = (crc << 1) ^ 0x07;
            } else {
                crc <<= 1;
            }
            bit += 1;
        }
        table[i] = crc;
        i += 1;
    }
    table
};

#[inline]
pub fn crc8(data: &[u8]) -> u8 {
    let mut crc = 0u8;
    for &b in data {
        crc = CRC8_TABLE[(crc ^ b) as usize];
    }
    crc
}

// ---- Data Structures ----

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct DownlinkCmd {
    pub cmd: u8,
    pub sl: u8,
    pub sr: u8,
    pub flags: u8,
    pub seq: u8,
}

impl DownlinkCmd {
    pub fn encode(cmd: u8, sl: i16, sr: i16, flags: u8, seq: u8) -> [u8; DN_LEN] {
        let (sl_b, sr_b) = if cmd == CMD_DRIVE {
            (sl.clamp(-100, 100) as i8 as u8, sr.clamp(-100, 100) as i8 as u8)
        } else {
            ((sl & 0xFF) as u8, (sr & 0xFF) as u8)
        };
        let mut frame = [DN_SYNC[0], DN_SYNC[1], cmd, sl_b, sr_b, flags, seq, 0];
        frame[7] = crc8(&frame[2..7]);
        frame
    }

    pub fn decode(frame: &[u8]) -> Result<Self, String> {
        if frame.len() != DN_LEN {
            return Err(format!("expected {} bytes for downlink, got {}", DN_LEN, frame.len()));
        }
        if frame[0..2] != DN_SYNC {
            return Err(format!("bad downlink sync: {:02X} {:02X}", frame[0], frame[1]));
        }
        let expected = crc8(&frame[2..7]);
        if expected != frame[7] {
            return Err(format!(
                "downlink CRC8 mismatch: got {:02X}, expected {:02X}",
                frame[7], expected
            ));
        }
        Ok(Self {
            cmd: frame[2],
            sl: frame[3],
            sr: frame[4],
            flags: frame[5],
            seq: frame[6],
        })
    }

    pub fn cmd_name(&self) -> &'static str {
        match self.cmd {
            CMD_DRIVE => "DRIVE",
            CMD_BRAKE => "BRAKE",
            CMD_SET_SPEED => "SET_SPEED",
            CMD_CALIB_IMU => "CALIB_IMU",
            CMD_SET_PID => "SET_PID",
            CMD_MODE => "MODE",
            _ => "UNKNOWN",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct UplinkTelemetry {
    pub pitch_deg: f32,
    pub roll_deg: f32,
    pub yaw_deg: f32,
    pub enc_l: i32,
    pub enc_r: i32,
    pub tof_cm: [u8; 4],
    pub vbat_v: f32,
    pub status: u8,
    pub tseq: u8,
    pub ack: u8,
    pub dn_lost: u8,
}

impl UplinkTelemetry {
    pub fn decode(frame: &[u8]) -> Result<Self, String> {
        if frame.len() != UP_LEN {
            return Err(format!("expected {} bytes for uplink, got {}", UP_LEN, frame.len()));
        }
        if frame[0..2] != UP_SYNC {
            return Err(format!("bad uplink sync: {:02X} {:02X}", frame[0], frame[1]));
        }
        let expected = crc8(&frame[2..19]);
        if expected != frame[19] {
            return Err(format!(
                "uplink CRC8 mismatch: got {:02X}, expected {:02X}",
                frame[19], expected
            ));
        }

        let ph = i16::from_be_bytes([frame[2], frame[3]]);
        let rl = i16::from_be_bytes([frame[4], frame[5]]);
        let el = frame[6] as i8;
        let er = frame[7] as i8;
        let tof_cm = [frame[8], frame[9], frame[10], frame[11]];
        let vb = frame[12];
        let status = frame[13];
        let yw = i16::from_be_bytes([frame[14], frame[15]]);
        let tseq = frame[16];
        let ack = frame[17];
        let dn_lost = frame[18];

        Ok(Self {
            pitch_deg: f32::from(ph) / 10.0,
            roll_deg: f32::from(rl) / 10.0,
            yaw_deg: f32::from(yw) / 10.0,
            enc_l: i32::from(el) * ENC_SCALE,
            enc_r: i32::from(er) * ENC_SCALE,
            tof_cm,
            vbat_v: f32::from(vb) / 10.0,
            status,
            tseq,
            ack,
            dn_lost,
        })
    }

    pub fn encode(&self) -> [u8; UP_LEN] {
        let ph = (self.pitch_deg * 10.0).round() as i16;
        let rl = (self.roll_deg * 10.0).round() as i16;
        let yw = (self.yaw_deg * 10.0).round() as i16;
        let el = (self.enc_l / ENC_SCALE).clamp(-128, 127) as i8 as u8;
        let er = (self.enc_r / ENC_SCALE).clamp(-128, 127) as i8 as u8;
        let vb = (self.vbat_v * 10.0).round().clamp(0.0, 255.0) as u8;

        let ph_b = ph.to_be_bytes();
        let rl_b = rl.to_be_bytes();
        let yw_b = yw.to_be_bytes();

        let mut frame = [
            UP_SYNC[0],
            UP_SYNC[1],
            ph_b[0],
            ph_b[1],
            rl_b[0],
            rl_b[1],
            el,
            er,
            self.tof_cm[0],
            self.tof_cm[1],
            self.tof_cm[2],
            self.tof_cm[3],
            vb,
            self.status,
            yw_b[0],
            yw_b[1],
            self.tseq,
            self.ack,
            self.dn_lost,
            0,
        ];
        frame[19] = crc8(&frame[2..19]);
        frame
    }

    pub fn fsm_state(&self) -> &'static str {
        let idx = ((self.status >> 4) & 0x07) as usize;
        FSM_STATES.get(idx).copied().unwrap_or("UNKNOWN")
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct LineTelemetry {
    pub left_raw: u16,
    pub right_raw: u16,
    pub threshold: u16,
    pub flags: u8,
}

impl LineTelemetry {
    pub fn decode(frame: &[u8]) -> Result<Self, String> {
        if frame.len() != LINE_LEN {
            return Err(format!("expected {} bytes for line frame, got {}", LINE_LEN, frame.len()));
        }
        if frame[0..2] != LINE_SYNC {
            return Err(format!("bad line sync: {:02X} {:02X}", frame[0], frame[1]));
        }
        let expected = crc8(&frame[2..9]);
        if expected != frame[9] {
            return Err(format!(
                "line CRC8 mismatch: got {:02X}, expected {:02X}",
                frame[9], expected
            ));
        }
        Ok(Self {
            left_raw: u16::from_be_bytes([frame[2], frame[3]]),
            right_raw: u16::from_be_bytes([frame[4], frame[5]]),
            threshold: u16::from_be_bytes([frame[6], frame[7]]),
            flags: frame[8],
        })
    }

    pub fn encode(&self) -> [u8; LINE_LEN] {
        let l = self.left_raw.to_be_bytes();
        let r = self.right_raw.to_be_bytes();
        let t = self.threshold.to_be_bytes();
        let mut frame = [
            LINE_SYNC[0],
            LINE_SYNC[1],
            l[0],
            l[1],
            r[0],
            r[1],
            t[0],
            t[1],
            self.flags,
            0,
        ];
        frame[9] = crc8(&frame[2..9]);
        frame
    }
}

// ---- ASCII $CMD*XX XOR Checksum Framer (matches firmware/xe/bluetooth.c) ----

pub fn ascii_xor(body: &str) -> u8 {
    body.bytes().fold(0u8, |acc, b| acc ^ b)
}

pub fn frame_ascii(input: &str) -> String {
    let trimmed = input.trim();
    let without_dollar = trimmed.strip_prefix('$').unwrap_or(trimmed);
    let body = without_dollar.split('*').next().unwrap_or(without_dollar);
    let cs = ascii_xor(body);
    format!("${}*{:02X}", body, cs)
}

// ---- Hex Helpers ----

pub fn parse_hex(input: &str) -> Result<Vec<u8>, String> {
    let cleaned: String = input
        .replace("0x", "")
        .replace("0X", "")
        .chars()
        .filter(|c| !c.is_whitespace() && *c != ',' && *c != ':' && *c != '-')
        .collect();

    if cleaned.is_empty() {
        return Err("empty hex input".to_string());
    }
    if cleaned.len() % 2 != 0 {
        return Err(format!("odd number of hex digits ({})", cleaned.len()));
    }

    let mut out = Vec::with_capacity(cleaned.len() / 2);
    for chunk in cleaned.as_bytes().chunks_exact(2) {
        let s = std::str::from_utf8(chunk).map_err(|_| "invalid UTF-8 in hex")?;
        let byte = u8::from_str_radix(s, 16)
            .map_err(|_| format!("invalid hex byte '{}'", s))?;
        out.push(byte);
    }
    Ok(out)
}

pub fn format_hex_spaced(bytes: &[u8]) -> String {
    bytes
        .iter()
        .map(|b| format!("{:02X}", b))
        .collect::<Vec<_>>()
        .join(" ")
}

pub fn format_hex_compact(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{:02X}", b)).collect()
}

// ---- CLI Handlers ----

fn parse_mode(s: &str) -> Result<u8, String> {
    match s.to_ascii_uppercase().as_str() {
        "RUN" | "1" => Ok(MODE_RUN),
        "ARM" | "2" => Ok(MODE_ARM),
        "MANUAL" | "3" => Ok(MODE_MANUAL),
        "RESUME" | "4" => Ok(MODE_RESUME),
        "CAL_GYRO" | "CAL" | "5" => Ok(MODE_CAL_GYRO),
        _ => Err(format!(
            "unknown mode '{}'; expected run|arm|manual|resume|cal_gyro (or 1..5)",
            s
        )),
    }
}

fn mode_name(m: u8) -> &'static str {
    match m {
        MODE_RUN => "RUN",
        MODE_ARM => "ARM",
        MODE_MANUAL => "MANUAL",
        MODE_RESUME => "RESUME",
        MODE_CAL_GYRO => "CAL_GYRO",
        _ => "UNKNOWN",
    }
}

fn cmd_frame(args: &[String]) -> Result<(), String> {
    if args.is_empty() {
        return Err("usage: mm_rs frame <drive|brake|mode|speed|calib|pid> ...".into());
    }
    let kind = args[0].to_ascii_lowercase();
    let frame = match kind.as_str() {
        "drive" => {
            if args.len() < 3 {
                return Err("usage: mm_rs frame drive <sl -100..100> <sr -100..100> [flags=0] [seq=0]".into());
            }
            let sl: i16 = args[1].parse().map_err(|_| format!("invalid sl '{}'", args[1]))?;
            let sr: i16 = args[2].parse().map_err(|_| format!("invalid sr '{}'", args[2]))?;
            let flags: u8 = args.get(3).map_or(Ok(0), |v| v.parse()).map_err(|_| "invalid flags")?;
            let seq: u8 = args.get(4).map_or(Ok(0), |v| v.parse()).map_err(|_| "invalid seq")?;
            DownlinkCmd::encode(CMD_DRIVE, sl, sr, flags, seq)
        }
        "brake" => {
            let seq: u8 = args.get(1).map_or(Ok(0), |v| v.parse()).map_err(|_| "invalid seq")?;
            DownlinkCmd::encode(CMD_BRAKE, 0, 0, 0, seq)
        }
        "speed" => {
            if args.len() < 2 {
                return Err("usage: mm_rs frame speed <percent 0..100> [seq=0]".into());
            }
            let pct: u8 = args[1].parse().map_err(|_| format!("invalid percent '{}'", args[1]))?;
            let seq: u8 = args.get(2).map_or(Ok(0), |v| v.parse()).map_err(|_| "invalid seq")?;
            DownlinkCmd::encode(CMD_SET_SPEED, i16::from(pct), 0, 0, seq)
        }
        "mode" => {
            if args.len() < 2 {
                return Err("usage: mm_rs frame mode <run|arm|manual|resume|cal_gyro> [token=1] [arg=0] [seq=0]".into());
            }
            let req = parse_mode(&args[1])?;
            let token: u8 = args.get(2).map_or(Ok(1), |v| v.parse()).map_err(|_| "invalid token")?;
            let arg: u8 = args.get(3).map_or(Ok(0), |v| v.parse()).map_err(|_| "invalid arg")?;
            let seq: u8 = args.get(4).map_or(Ok(0), |v| v.parse()).map_err(|_| "invalid seq")?;
            DownlinkCmd::encode(CMD_MODE, i16::from(req), i16::from(token & 0x7F), arg, seq)
        }
        "calib" => {
            let seq: u8 = args.get(1).map_or(Ok(0), |v| v.parse()).map_err(|_| "invalid seq")?;
            DownlinkCmd::encode(CMD_CALIB_IMU, 0, 0, 0, seq)
        }
        "pid" => {
            if args.len() < 4 {
                return Err("usage: mm_rs frame pid <kp> <ki> <kd> [seq=0]".into());
            }
            let kp: f32 = args[1].parse().map_err(|_| "invalid kp")?;
            let ki: f32 = args[2].parse().map_err(|_| "invalid ki")?;
            let kd: f32 = args[3].parse().map_err(|_| "invalid kd")?;
            let seq: u8 = args.get(4).map_or(Ok(0), |v| v.parse()).map_err(|_| "invalid seq")?;
            let r_kp = (kp / KP_SCALE).round().clamp(0.0, 255.0) as i16;
            let r_ki = (ki / KI_SCALE).round().clamp(0.0, 255.0) as i16;
            let r_kd = (kd / KD_SCALE).round().clamp(0.0, 255.0) as u8;
            DownlinkCmd::encode(CMD_SET_PID, r_kp, r_ki, r_kd, seq)
        }
        _ => return Err(format!("unknown frame type '{}'", kind)),
    };

    println!("HEX  : {}", format_hex_spaced(&frame));
    println!("RAW  : {}", format_hex_compact(&frame));
    println!("LEN  : {} bytes | CRC8=0x{:02X}", frame.len(), frame[7]);
    Ok(())
}

fn cmd_decode(args: &[String]) -> Result<(), String> {
    if args.is_empty() {
        return Err("usage: mm_rs decode <hex_bytes>".into());
    }
    let joined = args.join(" ");
    let bytes = parse_hex(&joined)?;

    match bytes.len() {
        DN_LEN => {
            let d = DownlinkCmd::decode(&bytes)?;
            println!("[DOWNLINK 8B] {} (0x{:02X}) | SEQ={} | CRC8=OK (0x{:02X})",
                d.cmd_name(), d.cmd, d.seq, bytes[7]);
            match d.cmd {
                CMD_DRIVE => {
                    let mut fl = Vec::new();
                    if (d.flags & FLAG_TURBO) != 0 { fl.push("TURBO"); }
                    if (d.flags & FLAG_AUTO) != 0 { fl.push("AUTO"); }
                    if (d.flags & FLAG_REV) != 0 { fl.push("REV"); }
                    let fl_str = if fl.is_empty() { "NONE".to_string() } else { fl.join("|") };
                    println!("  SL={}%  SR={}%  FLAGS=0x{:02X} ({})", d.sl as i8, d.sr as i8, d.flags, fl_str);
                }
                CMD_SET_SPEED => {
                    println!("  LIMIT={}%", d.sl);
                }
                CMD_MODE => {
                    println!("  REQ={} ({})  TOKEN={}  ARG=0x{:02X}",
                        mode_name(d.sl), d.sl, d.sr & 0x7F, d.flags);
                }
                CMD_SET_PID => {
                    println!("  Kp={:.3} (raw {})  Ki={:.2} (raw {})  Kd={:.3} (raw {})",
                        f32::from(d.sl) * KP_SCALE, d.sl,
                        f32::from(d.sr) * KI_SCALE, d.sr,
                        f32::from(d.flags) * KD_SCALE, d.flags);
                }
                _ => {
                    println!("  SL=0x{:02X}  SR=0x{:02X}  FLAGS=0x{:02X}", d.sl, d.sr, d.flags);
                }
            }
        }
        LINE_LEN => {
            let l = LineTelemetry::decode(&bytes)?;
            let mut fl = Vec::new();
            if (l.flags & LINE_LEFT_TAPE) != 0 { fl.push("LEFT_TAPE"); }
            if (l.flags & LINE_RIGHT_TAPE) != 0 { fl.push("RIGHT_TAPE"); }
            if (l.flags & LINE_GUARD_ARMED) != 0 { fl.push("GUARD_ARMED"); }
            if (l.flags & LINE_GUARD_ACTIVE) != 0 { fl.push("GUARD_ACTIVE"); }
            if (l.flags & LINE_RIGHT_OFF) != 0 { fl.push("RIGHT_OFF"); }
            let fl_str = if fl.is_empty() { "NONE".to_string() } else { fl.join("|") };
            println!("[LINE 10B] CRC8=OK (0x{:02X})", bytes[9]);
            println!("  ADC  : L={}  R={}  THR={}", l.left_raw, l.right_raw, l.threshold);
            println!("  FLAGS: 0x{:02X} ({})", l.flags, fl_str);
        }
        UP_LEN => {
            let u = UplinkTelemetry::decode(&bytes)?;
            let mut st_flags = Vec::new();
            if (u.status & ST_FAILSAFE) != 0 { st_flags.push("FAILSAFE"); }
            if (u.status & ST_LINK) != 0 { st_flags.push("LINK"); }
            if (u.status & ST_AUTO) != 0 { st_flags.push("AUTO"); }
            if (u.status & ST_VBAT_LOW) != 0 { st_flags.push("VBAT_LOW"); }
            if (u.status & ST_BTN_SW3) != 0 { st_flags.push("SW3"); }
            let st_str = if st_flags.is_empty() { "NONE".to_string() } else { st_flags.join("|") };

            let fmt_tof = |v: u8| -> String {
                if v == 0xFF { "---".into() } else { format!("{}cm", v) }
            };
            let ack_tok = u.ack & 0x7F;
            let ack_ref = if (u.ack & ACK_REFUSED) != 0 { "REFUSED" } else { "OK" };

            println!("[UPLINK 20B] FSM={} | VBAT={:.1}V | CRC8=OK (0x{:02X})",
                u.fsm_state(), u.vbat_v, bytes[19]);
            println!("  IMU  : pitch={:+.1} deg  roll={:+.1} deg  yaw={:+.1} deg",
                u.pitch_deg, u.roll_deg, u.yaw_deg);
            println!("  ENC  : L={:+} cnt  R={:+} cnt (x{})", u.enc_l, u.enc_r, ENC_SCALE);
            println!("  TOF  : DL={}  FL={}  FR={}  DR={}",
                fmt_tof(u.tof_cm[0]), fmt_tof(u.tof_cm[1]),
                fmt_tof(u.tof_cm[2]), fmt_tof(u.tof_cm[3]));
            println!("  STAT : 0x{:02X} ({}) | TSEQ={}  ACK={}({})  DN_LOST={}",
                u.status, st_str, u.tseq, ack_tok, ack_ref, u.dn_lost);
        }
        n => {
            return Err(format!(
                "unsupported frame length {} bytes (expected 8B downlink, 10B line, or 20B uplink)",
                n
            ));
        }
    }
    Ok(())
}

fn cmd_ascii(args: &[String]) -> Result<(), String> {
    if args.is_empty() {
        return Err("usage: mm_rs ascii <$CMD>".into());
    }
    let raw = args.join(" ");
    let framed = frame_ascii(&raw);
    let len = framed.len();
    let wire_len = len + 2; // including \r\n
    println!("FRAME: {}", framed);
    println!("LEN  : {} bytes ({} bytes with \\r\\n) | HM-10 MTU={} bytes",
        len, wire_len, HM10_MTU);
    if wire_len > HM10_MTU {
        println!(
            "WARN : exceeds HM-10 {}B BLE MTU ({}B wire / {}B body) — will split across GATT notifications!",
            HM10_MTU, wire_len, len
        );
    }
    Ok(())
}

fn cmd_bench() {
    const ITERS: u64 = 1_000_000;
    let sample_tlm = UplinkTelemetry {
        pitch_deg: -1.5,
        roll_deg: 2.3,
        yaw_deg: -179.4,
        enc_l: 120,
        enc_r: -96,
        tof_cm: [42, 18, 19, 255],
        vbat_v: 7.8,
        status: ST_LINK | ST_AUTO | (2 << 4),
        tseq: 0,
        ack: 5,
        dn_lost: 0,
    };

    let t0 = Instant::now();
    let mut acc: u64 = 0;
    for i in 0..ITERS {
        let seq = (i & 0xFF) as u8;
        let dn = DownlinkCmd::encode(CMD_DRIVE, 75, -40, FLAG_TURBO, seq);
        let dn_dec = DownlinkCmd::decode(black_box(&dn)).unwrap();

        let mut tlm = sample_tlm;
        tlm.tseq = seq;
        let up = tlm.encode();
        let up_dec = UplinkTelemetry::decode(black_box(&up)).unwrap();

        acc = acc
            .wrapping_add(u64::from(dn_dec.seq))
            .wrapping_add(u64::from(up_dec.tseq));
    }
    let elapsed = t0.elapsed();
    let secs = elapsed.as_secs_f64();
    // Each iteration does 1 downlink (enc+dec) + 1 uplink (enc+dec) = 2 full frame round-trips
    let iter_m = (ITERS as f64 / secs) / 1e6;
    let frame_ops_m = ((ITERS * 4) as f64 / secs) / 1e6;

    black_box(acc);
    println!("Benchmark ({} iterations: 8B downlink + 20B uplink encode+decode+CRC8):", ITERS);
    println!("  Elapsed    : {:.3} ms", secs * 1e3);
    println!("  Throughput : {:.2} M iter/sec ({:.2} M frame-ops/sec)", iter_m, frame_ops_m);
}

fn print_usage() {
    println!("mm_rs — UET Team 16 Micromouse binlink + $ASCII protocol CLI (std-only)");
    println!();
    println!("USAGE:");
    println!("  mm_rs frame <drive|brake|mode|speed|calib|pid> [args...]");
    println!("  mm_rs decode <hex_string>");
    println!("  mm_rs ascii <$CMD>");
    println!("  mm_rs bench");
}

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    if args.is_empty() {
        print_usage();
        return;
    }

    let res = match args[0].as_str() {
        "frame" => cmd_frame(&args[1..]),
        "decode" => cmd_decode(&args[1..]),
        "ascii" => cmd_ascii(&args[1..]),
        "bench" => {
            cmd_bench();
            Ok(())
        }
        "-h" | "--help" | "help" => {
            print_usage();
            Ok(())
        }
        other => Err(format!("unknown subcommand '{}' (run `mm_rs --help`)", other)),
    };

    if let Err(e) = res {
        eprintln!("error: {}", e);
        process::exit(1);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn crc8_bit_by_bit(data: &[u8]) -> u8 {
        let mut crc = 0u8;
        for &b in data {
            crc ^= b;
            for _ in 0..8 {
                crc = if (crc & 0x80) != 0 {
                    (crc << 1) ^ 0x07
                } else {
                    crc << 1
                };
            }
        }
        crc
    }

    #[test]
    fn test_crc8_standard_vector_and_lut_parity() {
        assert_eq!(crc8(b"123456789"), 0xF4);
        assert_eq!(crc8(b""), 0x00);
        for sample in [
            &b"123456789"[..],
            &[0x01, 0x32, 0xCE, 0x01, 0x07],
            &[0xFF, 0x00, 0xAA, 0x55, 0x12, 0x34, 0x56],
        ] {
            assert_eq!(crc8(sample), crc8_bit_by_bit(sample));
        }
    }

    #[test]
    fn test_downlink_encode_decode_and_clamping() {
        // DRIVE clamps SL/SR to -100..=100
        let frame = DownlinkCmd::encode(CMD_DRIVE, 150, -120, FLAG_TURBO | FLAG_REV, 42);
        assert_eq!(&frame[0..2], &DN_SYNC);
        assert_eq!(frame[2], CMD_DRIVE);
        assert_eq!(frame[3] as i8, 100);
        assert_eq!(frame[4] as i8, -100);
        assert_eq!(frame[5], FLAG_TURBO | FLAG_REV);
        assert_eq!(frame[6], 42);
        assert_eq!(frame[7], crc8(&frame[2..7]));

        let dec = DownlinkCmd::decode(&frame).expect("valid downlink");
        assert_eq!(dec.cmd, CMD_DRIVE);
        assert_eq!(dec.sl as i8, 100);
        assert_eq!(dec.sr as i8, -100);
        assert_eq!(dec.flags, FLAG_TURBO | FLAG_REV);
        assert_eq!(dec.seq, 42);

        // MODE must NOT clamp raw values
        let m_frame = DownlinkCmd::encode(CMD_MODE, i16::from(MODE_RESUME), 127, 0xFF, 9);
        let m_dec = DownlinkCmd::decode(&m_frame).expect("valid mode");
        assert_eq!(m_dec.sl, MODE_RESUME);
        assert_eq!(m_dec.sr, 127);
        assert_eq!(m_dec.flags, 0xFF);

        // Corrupt CRC must fail
        let mut bad = frame;
        bad[7] ^= 0x01;
        assert!(DownlinkCmd::decode(&bad).is_err());
    }

    #[test]
    fn test_uplink_20b_decode_roundtrip() {
        let orig = UplinkTelemetry {
            pitch_deg: -12.3,
            roll_deg: 4.5,
            yaw_deg: -178.9,
            enc_l: -48, // -12 * 4
            enc_r: 508, // 127 * 4
            tof_cm: [25, 10, 11, 255],
            vbat_v: 8.1,
            status: ST_LINK | ST_AUTO | ST_BTN_SW3 | (2 << 4), // FSM=RUN (2)
            tseq: 99,
            ack: ACK_REFUSED | 12,
            dn_lost: 3,
        };
        let raw = orig.encode();
        assert_eq!(raw.len(), UP_LEN);
        assert_eq!(&raw[0..2], &UP_SYNC);
        assert_eq!(raw[19], crc8(&raw[2..19]));

        let dec = UplinkTelemetry::decode(&raw).expect("valid uplink");
        assert!((dec.pitch_deg - (-12.3)).abs() < 1e-4);
        assert!((dec.roll_deg - 4.5).abs() < 1e-4);
        assert!((dec.yaw_deg - (-178.9)).abs() < 1e-4);
        assert_eq!(dec.enc_l, -48);
        assert_eq!(dec.enc_r, 508);
        assert_eq!(dec.tof_cm, [25, 10, 11, 255]);
        assert!((dec.vbat_v - 8.1).abs() < 1e-4);
        assert_eq!(dec.fsm_state(), "RUN");
        assert_eq!(dec.tseq, 99);
        assert_eq!(dec.ack, ACK_REFUSED | 12);
        assert_eq!(dec.dn_lost, 3);

        let mut bad = raw;
        bad[10] ^= 0xFF;
        assert!(UplinkTelemetry::decode(&bad).is_err());
    }

    #[test]
    fn test_line_10b_decode_roundtrip() {
        let orig = LineTelemetry {
            left_raw: 3412,
            right_raw: 512,
            threshold: 1800,
            flags: LINE_LEFT_TAPE | LINE_GUARD_ARMED | LINE_RIGHT_OFF,
        };
        let raw = orig.encode();
        assert_eq!(raw.len(), LINE_LEN);
        assert_eq!(&raw[0..2], &LINE_SYNC);
        assert_eq!(raw[9], crc8(&raw[2..9]));

        let dec = LineTelemetry::decode(&raw).expect("valid line");
        assert_eq!(dec, orig);

        let mut bad = raw;
        bad[9] ^= 0x80;
        assert!(LineTelemetry::decode(&bad).is_err());
    }

    #[test]
    fn test_ascii_xor_framing() {
        // Verified against desktop_hub/tools/test_ble_link.py: b"$TLM,0*49\r\n"
        assert_eq!(ascii_xor("TLM,0"), 0x49);
        assert_eq!(frame_ascii("$TLM,0"), "$TLM,0*49");
        assert_eq!(frame_ascii("TLM,0"), "$TLM,0*49");
        assert_eq!(frame_ascii("$TLM,0*FF"), "$TLM,0*49");
        assert_eq!(frame_ascii("$RUN"), format!("$RUN*{:02X}", b'R' ^ b'U' ^ b'N'));
    }

    #[test]
    fn test_parse_hex_formats() {
        assert_eq!(parse_hex("AA 55 02 00 00 00 00 84").unwrap(), vec![0xAA, 0x55, 0x02, 0, 0, 0, 0, 0x84]);
        assert_eq!(parse_hex("0xAA,0x55").unwrap(), vec![0xAA, 0x55]);
        assert!(parse_hex("ABC").is_err());
    }
}
