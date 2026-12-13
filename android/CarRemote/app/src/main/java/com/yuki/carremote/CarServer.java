package com.yuki.carremote;

import java.io.IOException;
import java.net.InetSocketAddress;
import java.nio.ByteBuffer;
import java.nio.channels.SelectionKey;
import java.nio.channels.Selector;
import java.nio.channels.ServerSocketChannel;
import java.nio.channels.SocketChannel;
import java.util.Iterator;

/** One nonblocking I/O thread: no command queue, no UI-thread socket writes. */
public final class CarServer {
    public interface Listener {
        void onState(boolean listening, ControlState.Snapshot state, String detail);
        void onLog(String line);
    }
    private final ControlState control = new ControlState();
    private final Listener listener;
    private volatile Selector selector;
    private volatile boolean stopping;
    private volatile long stopDeadline;
    private volatile boolean listening;
    private volatile String detail = "未启动";
    private Thread worker;
    private SocketChannel client;
    private ControlState.Frame outgoing;
    private ByteBuffer wire;
    private long wireSince;
    private final StringBuilder receiveLine = new StringBuilder();
    private boolean droppingLongLine;
    private boolean stopSent;

    public CarServer(Listener listener) { this.listener = listener; }
    public synchronized void start(String address, int port) {
        if (worker != null) throw new IllegalStateException("服务已经启动");
        if (port < 1 || port > 65535) throw new IllegalArgumentException("端口必须为 1~65535");
        worker = new Thread(() -> run(address, port), "car-tcp-server");
        worker.setDaemon(true);
        worker.start();
    }

    public void stop() {
        // The event loop gets a short opportunity to send 0, then closes even if blocked.
        synchronized (this) {
            if (stopping) return;
            control.stop(); stopDeadline = millis() + 250; stopping = true;
        }
        wake();
    }

    public synchronized boolean begin(char command, long owner) {
        if (stopping) return false;
        boolean accepted = control.begin(command, owner, millis());
        wake(); publish(); return accepted;
    }
    public synchronized void renew(long owner) {
        if (!stopping) control.renew(owner, millis());
    }
    public synchronized void release(long owner) {
        if (stopping) return;
        control.release(owner); wake(); publish();
    }
    public synchronized void emergencyStop() {
        if (stopping) return;
        control.stop(); wake(); publish();
    }
    public synchronized boolean select(ControlState.Mode mode) {
        if (stopping) return false;
        boolean accepted = control.select(mode); wake(); publish(); return accepted;
    }
    public synchronized boolean sendAscii(char command) {
        if (stopping) return false;
        boolean accepted = control.sendAscii(command); wake(); publish(); return accepted;
    }
    public boolean isAlive() { Thread thread = worker; return thread != null && thread.isAlive(); }
    public void awaitStopped(long timeoutMs) throws InterruptedException {
        Thread thread = worker; if (thread != null) thread.join(timeoutMs);
    }

    private void wake() {
        Selector current = selector; if (current != null) current.wakeup();
    }
    private void publish() { listener.onState(listening, control.snapshot(), detail); }

    private void run(String address, int port) {
        try (Selector selected = Selector.open(); ServerSocketChannel server = ServerSocketChannel.open()) {
            selector = selected;
            server.configureBlocking(false);
            server.socket().setReuseAddress(true);
            server.bind(new InetSocketAddress(address, port));
            server.register(selected, SelectionKey.OP_ACCEPT);
            listening = true; detail = address + ":" + server.socket().getLocalPort();
            listener.onLog("监听 " + detail); publish();
            ByteBuffer received = ByteBuffer.allocate(1024);
            while (!stopping || millis() < stopDeadline) {
                selected.select(25);
                Iterator<SelectionKey> keys = selected.selectedKeys().iterator();
                while (keys.hasNext()) {
                    SelectionKey key = keys.next(); keys.remove();
                    if (!key.isValid()) continue;
                    if (key.isAcceptable()) {
                        SocketChannel incoming = server.accept();
                        if (incoming == null) continue;
                        if (client != null || stopping) { incoming.close(); continue; }
                        incoming.configureBlocking(false);
                        incoming.socket().setTcpNoDelay(true);
                        incoming.socket().setSendBufferSize(1024);
                        incoming.register(selected, SelectionKey.OP_READ);
                        synchronized (this) {
                            client = incoming; receiveLine.setLength(0); droppingLongLine = false;
                            control.connected();
                            // A concurrent stop must never be turned into a new connection.
                            if (stopping) control.stop();
                        }
                        listener.onLog("小车接入 " + incoming.getRemoteAddress()); publish();
                    } else if (key.isReadable()) {
                        try {
                            received.clear();
                            int count = client.read(received);
                            if (count < 0) { disconnect("小车断开，等待重新连接"); continue; }
                            received.flip();
                            while (received.hasRemaining()) receive((char)(received.get() & 0xff));
                        } catch (IOException e) { disconnect("接收中断：" + e.getMessage()); }
                    }
                }
                if (client != null) {
                    try { flush(); }
                    catch (IOException e) { disconnect("发送中断：" + e.getMessage()); }
                }
                if (stopping && (client == null || stopSent)) break;
            }
        } catch (IOException | RuntimeException e) {
            detail = "监听失败：" + e.getMessage(); listener.onLog(detail);
        } finally {
            closeClient(); control.disconnected(); selector = null;
            listening = false;
            if (!detail.startsWith("监听失败：")) detail = "监听已关闭";
            publish();
        }
    }

    private void flush() throws IOException {
        long now = millis();
        if (outgoing != null && !control.isCurrent(outgoing)) { outgoing = null; wire = null; }
        if (outgoing == null) {
            outgoing = control.next(now);
            if (outgoing != null) {
                wire = ByteBuffer.wrap(new byte[] {(byte)outgoing.command}); wireSince = now;
            }
        }
        if (wire == null) return;
        if (now - wireSince >= 500) throw new IOException("网络拥塞，已断开以停止旧动作");
        client.write(wire);
        if (!wire.hasRemaining()) {
            if (stopping && outgoing.command == '0') stopSent = true;
            if (!ControlState.isMotion(outgoing.command)) listener.onLog("发送 " + outgoing.command);
            if (outgoing.command == '0') publish();
            wire = null; outgoing = null;
        }
    }

    private void receive(char c) {
        if (c == '\n') {
            if (!droppingLongLine && receiveLine.length() > 0) {
                String line = receiveLine.toString();
                control.receiveLine(line); listener.onLog("接收 " + line); publish();
            }
            receiveLine.setLength(0); droppingLongLine = false;
        } else if (c != '\r' && !droppingLongLine) {
            if (receiveLine.length() < 512) receiveLine.append(c >= 32 && c < 127 ? c : '.');
            else { receiveLine.setLength(0); droppingLongLine = true; }
        }
    }

    private void disconnect(String reason) {
        closeClient(); control.disconnected(); listener.onLog(reason); publish();
    }
    private void closeClient() {
        if (client != null) { try { client.close(); } catch (IOException ignored) { } }
        client = null; outgoing = null; wire = null;
        receiveLine.setLength(0); droppingLongLine = false;
    }
    static long millis() { return System.nanoTime() / 1000000L; }
}
