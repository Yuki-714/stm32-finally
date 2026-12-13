package com.yuki.carremote;

import java.io.InputStream;
import java.net.ServerSocket;
import java.net.Socket;
import java.net.SocketTimeoutException;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicReference;
import java.util.function.BooleanSupplier;

public final class CoreTest {
    private static int checks;
    static void check(boolean condition, String message) {
        ++checks; if (!condition) throw new AssertionError(message);
    }
    static char frame(ControlState state, long now) {
        ControlState.Frame frame = state.next(now);
        check(frame != null, "expected frame at " + now); return frame.command;
    }
    static ControlState manual() {
        ControlState state = new ControlState(); state.connected();
        check(frame(state, 0) == '0', "connect must stop");
        check(!state.begin('2', 1, 0), "no motion until manual ACK");
        state.receiveLine("MODE=MANUAL STOP"); return state;
    }
    static void stateTests() {
        ControlState state = manual();
        check(state.begin('2', 1, 0), "start forward");
        check(frame(state, 0) == '2', "ASCII 2, not binary 0x02");
        check(state.next(199) == null, "repeat not early");
        state.renew(1, 200); check(frame(state, 200) == '2', "200 ms repeat");
        check(!state.begin('8', 2, 201), "second finger cannot replace held direction");
        state.release(999); check(state.snapshot().motion == '2', "stale release ignored");
        ControlState.Frame stale = state.next(400);
        state.release(1);
        check(!state.isCurrent(stale), "release invalidates unsent movement");
        check(frame(state, 401) == '0', "release stops");
        check(state.next(1000) == null, "no movement after release");
        state.receiveLine("MODE=MANUAL STOP");
        for (char direction : new char[] {'2','8','4','6','1','3'}) {
            check(state.begin(direction, direction, 2000), "all six directions supported");
            check(frame(state, 2000) == direction, "direction mapping");
            state.release(direction); check(frame(state, 2001) == '0', "stop between directions");
            state.receiveLine("MODE=MANUAL STOP");
        }
        check(state.select(ControlState.Mode.TRACK), "select track");
        check(frame(state, 3000) == 'T', "original track protocol");
        state.receiveLine("MODE=MANUAL STOP");
        check(!state.snapshot().canDrive(), "late manual ACK cannot enable drive during track request");
        state.receiveLine("RX:MODE=TRACK");
        check(state.snapshot().confirmed == ControlState.Mode.UNKNOWN, "echo isn't mode ACK");
        state.receiveLine("MODE=TRACK");
        check(state.snapshot().confirmed == ControlState.Mode.TRACK, "track ACK");
        check(!state.begin('2', 3, 3000), "motion cannot override autonomy");
        check(!state.sendAscii('2'), "debug movement also gated by manual mode");
        check(state.sendAscii('0'), "global stop in auto mode");
        check(frame(state, 3001) == '0', "global stop wire value");
        state.receiveLine("MODE=MANUAL STOP");
        check(state.sendAscii('8'), "single debug send accepted");
        check(frame(state, 3100) == '8', "single debug reverse");
        check(state.next(3300) == null, "debug send does not auto-repeat");
        check(!state.sendAscii('x') && !state.sendAscii((char)2), "reject unsupported / raw numeric byte");
        check(state.begin('6', 8, 4000), "lease start"); frame(state, 4000);
        check(frame(state, 4600) == '0', "stalled UI lease stops repeat");
        state.disconnected(); check(state.next(9999) == null, "disconnect clears all commands");
        state.connected(); check(frame(state, 10000) == '0', "reconnect always stops");
        check(!state.snapshot().canDrive(), "reconnect requires new ACK");
        state.receiveLine("MODE=MANUAL STOP");
        check(state.next(11000) == null, "reconnect never restores old movement");
        for (ControlState.Mode mode : ControlState.Mode.values()) {
            if (mode == ControlState.Mode.UNKNOWN) continue;
            check(state.sendAscii(mode.command), "all existing mode letters supported");
            check(frame(state, 12000) == mode.command, "mode mapping");
            state.receiveLine("MODE=" + mode.reply);
            check(state.snapshot().confirmed == mode, "mode confirmed only by matching reply");
        }
    }
    static void until(BooleanSupplier condition, String message) throws Exception {
        long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(4);
        while (!condition.getAsBoolean() && System.nanoTime() < deadline) Thread.sleep(10);
        check(condition.getAsBoolean(), message);
    }
    static void send(Socket peer, String text) throws Exception {
        peer.getOutputStream().write(text.getBytes(StandardCharsets.US_ASCII));
        peer.getOutputStream().flush();
    }
    static void expect(InputStream input, char expected) throws Exception {
        int received = input.read(); check(received == expected, "expected " + expected + ", got " + received);
    }
    static void noData(Socket peer) throws Exception {
        peer.setSoTimeout(260);
        try { throw new AssertionError("unexpected byte: " + peer.getInputStream().read()); }
        catch (SocketTimeoutException expected) { ++checks; }
        finally { peer.setSoTimeout(3000); }
    }
    static void socketTests() throws Exception {
        int port;
        try (ServerSocket reserve = new ServerSocket(0)) { port = reserve.getLocalPort(); }
        AtomicReference<ControlState.Snapshot> latest = new AtomicReference<>();
        CountDownLatch listening = new CountDownLatch(1);
        CarServer server = new CarServer(new CarServer.Listener() {
            public void onState(boolean active, ControlState.Snapshot state, String detail) {
                latest.set(state); if (active) listening.countDown();
            }
            public void onLog(String text) { }
        });
        server.start("127.0.0.1", port);
        check(listening.await(4, TimeUnit.SECONDS), "server starts");
        try {
            try (Socket peer = new Socket("127.0.0.1", port)) {
                peer.setSoTimeout(3000); InputStream input = peer.getInputStream();
                expect(input, '0');
                send(peer, "MODE=MAN");
                check(!server.begin('2', 1), "partial TCP ACK doesn't enable movement");
                send(peer, "UAL STOP\r\n");
                until(() -> latest.get().canDrive(), "fragmented ACK assembled");
                check(server.begin('2', 1), "network forward"); expect(input, '2');
                server.renew(1); expect(input, '2');
                server.release(1); expect(input, '0'); noData(peer);
                check(server.select(ControlState.Mode.FOLLOW), "network select follow"); expect(input, 'F');
                send(peer, "RX:F\r\nMODE=FOLLOW\r\n");
                until(() -> latest.get().confirmed == ControlState.Mode.FOLLOW, "multiple TCP lines parsed");
                check(!server.begin('8', 2), "automatic mode blocks held movement");
                server.emergencyStop(); expect(input, '0');
                // An oversized malformed line must never be treated as a mode ACK.
                send(peer, new String(new char[700]).replace('\0','X') + "MODE=MANUAL STOP\n");
                check(!server.begin('8', 2), "oversized fake ACK rejected");
                send(peer, "MODE=MANUAL STOP\r\n");
                until(() -> latest.get().canDrive(), "parser recovers after oversized line");
                check(server.sendAscii('8'), "network single-send reverse"); expect(input, '8'); noData(peer);
                try (Socket extra = new Socket("127.0.0.1", port)) {
                    extra.setSoTimeout(3000); check(extra.getInputStream().read() == -1, "second controller rejected");
                }
            }
            until(() -> !latest.get().connected, "disconnect detected");
            try (Socket peer = new Socket("127.0.0.1", port)) {
                peer.setSoTimeout(3000); expect(peer.getInputStream(), '0'); noData(peer);
                send(peer, "MODE=MANUAL STOP\r\n");
                until(() -> latest.get().canDrive(), "reconnected manual handshake");
                check(server.begin('6', 3), "move before background"); expect(peer.getInputStream(), '6');
                server.stop(); expect(peer.getInputStream(), '0');
                check(peer.getInputStream().read() == -1, "background sends stop then closes TCP");
            }
            server.awaitStopped(2000); check(!server.isAlive(), "background closes worker");
            check(!server.begin('2', 5) && !server.sendAscii('2'), "closed session rejects commands");
        } finally { server.stop(); server.awaitStopped(2000); }
        CarServer early = new CarServer(new CarServer.Listener() {
            public void onState(boolean active, ControlState.Snapshot state, String detail) { }
            public void onLog(String text) { }
        });
        early.start("127.0.0.1", port); early.stop(); early.awaitStopped(2000);
        check(!early.isAlive(), "stop during startup never leaves server running");
        try (ServerSocket occupied = new ServerSocket(0)) {
            AtomicReference<String> error = new AtomicReference<>("");
            CarServer blocked = new CarServer(new CarServer.Listener() {
                public void onState(boolean active, ControlState.Snapshot state, String detail) { error.set(detail); }
                public void onLog(String text) { }
            });
            blocked.start("127.0.0.1", occupied.getLocalPort()); blocked.awaitStopped(2000);
            check(!blocked.isAlive(), "occupied port doesn't leave a worker running");
            check(error.get().startsWith("监听失败："), "occupied port failure reaches UI state");
        }
    }
    public static void main(String[] args) throws Exception {
        stateTests(); socketTests();
        System.out.println("PASS: " + checks + " checks (protocol, repeat, lease, mode ACK, real TCP, reconnect, background stop)");
    }
}
