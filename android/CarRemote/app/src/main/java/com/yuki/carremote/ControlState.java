package com.yuki.carremote;

/** Wire protocol and motion state; deliberately has no Android dependencies. */
public final class ControlState {
    public enum Mode {
        UNKNOWN('?', "等待确认", ""), MANUAL('M', "手动遥控", "MANUAL STOP"),
        TRACK('T', "循迹", "TRACK"), FOLLOW('F', "跟随", "FOLLOW"),
        AVOID('A', "转向避障", "AVOID"), AVOID_STOP('P', "停车避障", "AVOID_STOP"),
        MEASURE('S', "只测距", "MEASURE STOP"), WIFI_TEST('W', "联网测试", "WIFI_TEST STOP");
        public final char command;
        public final String label;
        final String reply;
        Mode(char command, String label, String reply) {
            this.command = command; this.label = label; this.reply = reply;
        }
    }

    public static final class Snapshot {
        public final boolean connected;
        public final Mode confirmed, requested;
        public final char motion;
        Snapshot(boolean connected, Mode confirmed, Mode requested, char motion) {
            this.connected = connected; this.confirmed = confirmed;
            this.requested = requested; this.motion = motion;
        }
        public boolean canDrive() {
            return connected && confirmed == Mode.MANUAL && requested == Mode.MANUAL;
        }
    }

    public static final class Frame {
        public final char command;
        public final long revision;
        Frame(char command, long revision) { this.command = command; this.revision = revision; }
    }

    private boolean connected;
    private Mode confirmed = Mode.UNKNOWN, requested = Mode.UNKNOWN;
    private char motion;
    private long owner = -1, lastMotionMs, lastLeaseMs, revision;
    private int pending = -1;

    public synchronized void connected() {
        connected = true;
        stop(); // A fresh connection always starts by stopping and requesting manual mode.
    }

    public synchronized void disconnected() {
        connected = false; confirmed = requested = Mode.UNKNOWN;
        motion = 0; owner = -1; pending = -1; ++revision;
    }

    public synchronized Snapshot snapshot() {
        return new Snapshot(connected, confirmed, requested, motion);
    }

    public synchronized void stop() {
        motion = 0; owner = -1; ++revision;
        if (connected) {
            requested = Mode.MANUAL; confirmed = Mode.UNKNOWN; pending = '0';
        } else { pending = -1; }
    }

    public synchronized boolean select(Mode mode) {
        if (!connected || mode == Mode.UNKNOWN) return false;
        motion = 0; owner = -1; ++revision;
        requested = mode; confirmed = Mode.UNKNOWN; pending = mode.command;
        return true;
    }

    public synchronized boolean begin(char command, long gesture, long nowMs) {
        if (!isMotion(command) || !snapshot().canDrive() || owner != -1) return false;
        motion = command; owner = gesture; lastMotionMs = Long.MIN_VALUE;
        lastLeaseMs = nowMs;
        pending = -1; ++revision;
        return true;
    }

    public synchronized void release(long gesture) {
        if (owner == gesture) stop();
    }

    public synchronized void renew(long gesture, long nowMs) {
        if (owner == gesture && motion != 0) lastLeaseMs = nowMs;
    }

    public synchronized boolean sendAscii(char command) {
        if (!connected) return false;
        if (command == '0') { stop(); return true; }
        for (Mode mode : Mode.values()) {
            if (mode != Mode.UNKNOWN && mode.command == command) return select(mode);
        }
        if (isMotion(command) && snapshot().canDrive()) {
            motion = 0; owner = -1; pending = command; ++revision;
            return true; // Debug input is a single send, never a latched movement.
        }
        return false;
    }

    public synchronized Frame next(long nowMs) {
        if (!connected) return null;
        // Repeats require a responsive foreground UI, even if the I/O thread is alive.
        if (motion != 0 && nowMs - lastLeaseMs >= 600) stop();
        if (pending != -1) {
            char command = (char)pending; pending = -1;
            return new Frame(command, revision);
        }
        if (motion != 0 && (lastMotionMs == Long.MIN_VALUE || nowMs - lastMotionMs >= 200)) {
            lastMotionMs = nowMs;
            return new Frame(motion, revision);
        }
        return null;
    }

    public synchronized boolean isCurrent(Frame frame) {
        return connected && frame.revision == revision;
    }

    public synchronized void receiveLine(String line) {
        // Never interpret RX echo or a fragment of an arbitrary string as a mode ACK.
        if (line.equals("ERR=COMMAND MODE=MANUAL STOP")) {
            motion = 0; owner = -1; pending = -1; ++revision;
            confirmed = requested = Mode.MANUAL;
            return;
        }
        if (!line.startsWith("MODE=")) return;
        String reply = line.substring(5);
        if (requested != Mode.UNKNOWN && requested.reply.equals(reply)) confirmed = requested;
    }

    public static boolean isMotion(char c) {
        return c == '2' || c == '8' || c == '4' || c == '6' || c == '1' || c == '3';
    }
}
