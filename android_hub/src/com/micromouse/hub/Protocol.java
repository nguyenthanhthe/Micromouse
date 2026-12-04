package com.micromouse.hub;

import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.Map;
import java.util.Random;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Binary + ASCII protocol codec mirroring firmware/xe/bluetooth.c and desktop_hub/core/framing.py.
 * Big-endian multi-byte fields, CRC-8 poly 0x07 init 0x00, 20B HM-10 MTU discipline.
 */
public final class Protocol {
    public static final int DN_LEN = 8;
    public static final int UP_LEN = 20;
    public static final int LINE_LEN = 10;

    public static final int DN_SYNC0 = 0xAA;
    public static final int DN_SYNC1 = 0x55;
    public static final int UP_SYNC0 = 0x55;
    public static final int UP_SYNC1 = 0xAA;
    public static final int LINE_SYNC0 = 0x55;
    public static final int LINE_SYNC1 = 0xAB;

    public static final int CMD_DRIVE = 1;
    public static final int CMD_BRAKE = 2;
    public static final int CMD_SET_SPEED = 3;
    public static final int CMD_CALIB_IMU = 4;
    public static final int CMD_SET_PID = 5;
    public static final int CMD_MODE = 6;

    public static final int MODE_RUN = 1;
    public static final int MODE_ARM = 2;
    public static final int MODE_MANUAL = 3;
    public static final int MODE_RESUME = 4;
    public static final int MODE_CAL_GYRO = 5;

    public static final int FLAG_TURBO = 0x01;
    public static final int FLAG_AUTO = 0x02;
    public static final int FLAG_REV = 0x04;

    public static final int ST_FAILSAFE = 0x01;
    public static final int ST_LINK = 0x02;
    public static final int ST_AUTO = 0x04;
    public static final int ST_VBAT_LOW = 0x08;
    public static final int ST_BTN_SW3 = 0x80;

    public static final int LINE_LEFT_TAPE = 0x01;
    public static final int LINE_RIGHT_TAPE = 0x02;
    public static final int LINE_GUARD_ARMED = 0x04;
    public static final int LINE_GUARD_ACTIVE = 0x08;
    public static final int LINE_RIGHT_OFF = 0x10;

    public static final int ENC_SCALE = 4;
    public static final int SEQ_RESYNC = 64;

    public static final String[] FSM_STATES = {
            "ARMED", "START_DELAY", "RUN", "RECOVERY", "FINISHED", "MANUAL", "CALIBRATE"
    };

    private static final Pattern SENTENCE_START = Pattern.compile("#|\\$(?=[A-Z])");

    private Protocol() {}

    public static String modeName(int req) {
        return switch (req) {
            case MODE_RUN -> "RUN";
            case MODE_ARM -> "ARM";
            case MODE_MANUAL -> "MANUAL";
            case MODE_RESUME -> "RESUME";
            case MODE_CAL_GYRO -> "CAL_GYRO";
            default -> "MODE#" + req;
        };
    }

    public static String fsmName(int status) {
        int i = (status >> 4) & 0x07;
        return i < FSM_STATES.length ? FSM_STATES[i] : ("?" + i);
    }

    public static int crc8(byte[] data, int offset, int len) {
        int crc = 0;
        for (int i = offset; i < offset + len; i++) {
            crc ^= (data[i] & 0xFF);
            for (int b = 0; b < 8; b++) {
                crc = ((crc & 0x80) != 0) ? (((crc << 1) ^ 0x07) & 0xFF) : ((crc << 1) & 0xFF);
            }
        }
        return crc;
    }

    /** Build 8-byte downlink frame into a newly allocated or provided 8-byte buffer. */
    public static byte[] buildCommand(int cmd, int sl, int sr, int flags, int seq) {
        if (cmd == CMD_DRIVE) {
            sl = Math.max(-100, Math.min(100, sl));
            sr = Math.max(-100, Math.min(100, sr));
        }
        byte[] f = new byte[DN_LEN];
        f[0] = (byte) DN_SYNC0;
        f[1] = (byte) DN_SYNC1;
        f[2] = (byte) (cmd & 0xFF);
        f[3] = (byte) (sl & 0xFF);
        f[4] = (byte) (sr & 0xFF);
        f[5] = (byte) (flags & 0xFF);
        f[6] = (byte) (seq & 0xFF);
        f[7] = (byte) crc8(f, 2, 5);
        return f;
    }

    /** Format ASCII '$' command with XOR checksum over body without '$'. */
    public static byte[] formatAscii(String raw, Map<String, Integer> paramIndex) {
        String t = raw.trim();
        // Shorten $SET,<NAME>,<VAL> -> $SET,#<idx>,<VAL> when > 20 bytes (HM-10 MTU)
        byte[] candidate = appendChecksum(t);
        if (candidate.length > 20 && paramIndex != null) {
            String[] parts = t.split(",");
            if (parts.length == 3 && "$SET".equalsIgnoreCase(parts[0])) {
                Integer idx = paramIndex.get(parts[1].toUpperCase());
                if (idx != null) {
                    candidate = appendChecksum("$SET,#" + idx + "," + parts[2]);
                }
            }
        }
        return candidate;
    }

    private static byte[] appendChecksum(String t) {
        if (t.contains("*")) {
            return (t + "\n").getBytes(StandardCharsets.US_ASCII);
        }
        String body = t.startsWith("$") ? t.substring(1) : t;
        int cs = 0;
        for (int i = 0; i < body.length(); i++) {
            cs ^= (body.charAt(i) & 0xFF);
        }
        String framed = String.format("%s*%02X\n", t, cs);
        return framed.getBytes(StandardCharsets.US_ASCII);
    }

    /** Map ASCII mode aliases ($RUN/$ARM/$MAN/$RESUME[,n]/$CAL,GYRO) to {req, arg}, or null. */
    public static int[] modeOf(String text) {
        String t = text.trim();
        int star = t.indexOf('*');
        if (star >= 0) t = t.substring(0, star);
        t = t.toUpperCase();
        return switch (t) {
            case "$RUN" -> new int[]{MODE_RUN, 0xFF};
            case "$ARM" -> new int[]{MODE_ARM, 0xFF};
            case "$MAN" -> new int[]{MODE_MANUAL, 0xFF};
            case "$RESUME" -> new int[]{MODE_RESUME, 0xFF};
            case "$CAL,GYRO" -> new int[]{MODE_CAL_GYRO, 0xFF};
            default -> {
                if (t.startsWith("$RESUME,")) {
                    try {
                        int part = Integer.parseInt(t.substring(8).trim());
                        yield new int[]{MODE_RESUME, part & 0xFF};
                    } catch (NumberFormatException ignored) {}
                }
                yield null;
            }
        };
    }

    public static int beU16(byte[] b, int off) {
        return ((b[off] & 0xFF) << 8) | (b[off + 1] & 0xFF);
    }

    public static short beS16(byte[] b, int off) {
        return (short) (((b[off] & 0xFF) << 8) | (b[off + 1] & 0xFF));
    }

    /**
     * Streaming parser for interleaved 20B telemetry (55 AA), 10B line telemetry (55 AB),
     * and ASCII lines ('#...' or '$...'). Pre-allocated buffers to avoid Helio P35 GC churn.
     */
    public static final class StreamParser {
        public interface Callback {
            void onTelemetry(float pitch, float roll, float yaw, int encL, int encR,
                             int t0, int t1, int t2, int t3, float vbat, int status,
                             int tseq, int ack, int dnLost);
            void onLineTelemetry(int leftRaw, int rightRaw, int threshold, int flags);
            void onAsciiLine(String line);
            void onCrcError();
            void onUplinkLost(int count);
        }

        private final byte[] ring = new byte[512];
        private int len = 0;
        private int lastTseq = -1;
        private final StringBuilder asciiBuf = new StringBuilder(220);

        public void reset() {
            len = 0;
            lastTseq = -1;
            asciiBuf.setLength(0);
        }

        public void feed(byte[] chunk, Callback cb) {
            if (chunk == null || chunk.length == 0) return;
            if (len + chunk.length > ring.length) {
                len = 0; // overflow safety
            }
            System.arraycopy(chunk, 0, ring, len, chunk.length);
            len += chunk.length;

            int pos = 0;
            while (pos < len) {
                int b0 = ring[pos] & 0xFF;
                if (b0 == UP_SYNC0) {
                    if (pos + 1 >= len) break; // need second sync byte
                    int b1 = ring[pos + 1] & 0xFF;
                    if (b1 == UP_SYNC1) {
                        if (pos + UP_LEN > len) break; // wait for full 20B frame
                        int expected = crc8(ring, pos + 2, 17);
                        int got = ring[pos + 19] & 0xFF;
                        if (expected == got) {
                            dispatchTelemetry(ring, pos, cb);
                            pos += UP_LEN;
                            continue;
                        } else {
                            cb.onCrcError();
                            pos += 1;
                            continue;
                        }
                    } else if (b1 == LINE_SYNC1) {
                        if (pos + LINE_LEN > len) break; // wait for full 10B frame
                        int expected = crc8(ring, pos + 2, 7);
                        int got = ring[pos + 9] & 0xFF;
                        if (expected == got) {
                            dispatchLine(ring, pos, cb);
                            pos += LINE_LEN;
                            continue;
                        } else {
                            cb.onCrcError();
                            pos += 1;
                            continue;
                        }
                    }
                }
                // Not a binary sync header -> offer byte to ASCII line buffer
                feedAsciiByte(b0, cb);
                pos++;
            }

            if (pos > 0) {
                int rem = len - pos;
                if (rem > 0) System.arraycopy(ring, pos, ring, 0, rem);
                len = rem;
            }
        }

        private void dispatchTelemetry(byte[] b, int p, Callback cb) {
            float pitch = beS16(b, p + 2) / 10.0f;
            float roll = beS16(b, p + 4) / 10.0f;
            int encL = b[p + 6] * ENC_SCALE; // signed int8 * 4
            int encR = b[p + 7] * ENC_SCALE;
            int t0 = b[p + 8] & 0xFF;
            int t1 = b[p + 9] & 0xFF;
            int t2 = b[p + 10] & 0xFF;
            int t3 = b[p + 11] & 0xFF;
            float vbat = (b[p + 12] & 0xFF) / 10.0f;
            int status = b[p + 13] & 0xFF;
            float yaw = beS16(b, p + 14) / 10.0f;
            int tseq = b[p + 16] & 0xFF;
            int ack = b[p + 17] & 0xFF;
            int dnLost = b[p + 18] & 0xFF;

            if (lastTseq >= 0) {
                int gap = (tseq - lastTseq - 1) & 0xFF;
                if (gap > 0 && gap < SEQ_RESYNC) {
                    cb.onUplinkLost(gap);
                }
            }
            lastTseq = tseq;
            cb.onTelemetry(pitch, roll, yaw, encL, encR, t0, t1, t2, t3, vbat, status, tseq, ack, dnLost);
        }

        private void dispatchLine(byte[] b, int p, Callback cb) {
            int lRaw = beU16(b, p + 2);
            int rRaw = beU16(b, p + 4);
            int thr = beU16(b, p + 6);
            int flags = b[p + 8] & 0xFF;
            cb.onLineTelemetry(lRaw, rRaw, thr, flags);
        }

        private void feedAsciiByte(int b, Callback cb) {
            if (b == '\r' || b == '\n') {
                if (asciiBuf.length() > 0) {
                    String s = asciiBuf.toString();
                    asciiBuf.setLength(0);
                    Matcher m = SENTENCE_START.matcher(s);
                    if (m.find()) {
                        String clean = s.substring(m.start()).trim();
                        if (!clean.isEmpty()) cb.onAsciiLine(clean);
                    }
                }
                return;
            }
            if (b < 32 || b >= 127) {
                asciiBuf.setLength(0); // binary garbage resets ASCII buffer
                return;
            }
            if (asciiBuf.length() < 200) {
                asciiBuf.append((char) b);
            } else {
                asciiBuf.setLength(0);
            }
        }
    }

    /** Reliable MODE channel: FIFO + unique token 1..127 + 150ms retry + 3.0s timeout. */
    public static final class ModeChannel {
        public interface Listener {
            void onModeDone(String name, String verdict);
        }

        private static final long RETRY_MS = 150L;
        private static final long TIMEOUT_MS = 3000L;

        private static final class Req {
            final int req;
            final int arg;
            final String name;
            int token;
            long t0;
            long lastTx;
            int tries;

            Req(int req, int arg, String name) {
                this.req = req;
                this.arg = arg & 0xFF;
                this.name = name;
            }
        }

        private final ArrayDeque<Req> queue = new ArrayDeque<>();
        private Req cur;
        private int token = 1 + new Random().nextInt(127);
        private int lastAckToken = 0;

        public int okCount, refusedCount, timeoutCount, retryCount;

        private int nextToken() {
            while (true) {
                token = (token % 127) + 1;
                if (token != lastAckToken) return token;
            }
        }

        public synchronized void request(int req, int arg) {
            queue.offer(new Req(req, arg, modeName(req)));
        }

        public synchronized byte[] pollDue(long nowMs, int seq, Listener listener) {
            if (cur == null) {
                cur = queue.poll();
                if (cur == null) return null;
                cur.t0 = nowMs;
                cur.token = nextToken();
                cur.lastTx = 0;
                cur.tries = 0;
            }
            if (nowMs - cur.t0 > TIMEOUT_MS) {
                timeoutCount++;
                String n = cur.name;
                cur = null;
                if (listener != null) listener.onModeDone(n, "timeout");
                return pollDue(nowMs, seq, listener);
            }
            if (cur.lastTx != 0 && nowMs - cur.lastTx < RETRY_MS) {
                return null;
            }
            if (cur.tries > 0) retryCount++;
            cur.lastTx = nowMs;
            cur.tries++;
            return buildCommand(CMD_MODE, cur.req, cur.token, cur.arg, seq);
        }

        public synchronized void onAck(int ack, Listener listener) {
            int tok = ack & 0x7F;
            lastAckToken = tok;
            if (cur == null || tok != cur.token) return;
            boolean refused = (ack & 0x80) != 0;
            if (refused) refusedCount++; else okCount++;
            String n = cur.name;
            cur = null;
            if (listener != null) listener.onModeDone(n, refused ? "refused" : "ok");
        }
    }
}
