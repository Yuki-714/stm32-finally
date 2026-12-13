package com.yuki.carremote;

import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.SocketException;
import java.nio.charset.StandardCharsets;

/** Development-only TCP client. Never included in the APK or car firmware. */
public final class MockCar {
    public static void main(String[] args) throws Exception {
        if (args.length != 2) throw new IllegalArgumentException("MockCar PHONE_WIFI_IP PORT");
        try (Socket socket = new Socket()) {
            socket.connect(new InetSocketAddress(args[0], Integer.parseInt(args[1])), 5000);
            socket.setTcpNoDelay(true);
            socket.getOutputStream().write("hello!!! I am ESP-01S\r\n".getBytes(StandardCharsets.US_ASCII));
            try {
              int value;
              while ((value = socket.getInputStream().read()) != -1) {
                char command = (char)value;
                System.out.println("ASCII=" + command + " HEX=" + Integer.toHexString(value));
                String reply = null;
                switch (command) {
                    case '0': case 'M': reply = "MANUAL STOP"; break;
                    case 'T': reply = "TRACK"; break;
                    case 'F': reply = "FOLLOW"; break;
                    case 'A': reply = "AVOID"; break;
                    case 'P': reply = "AVOID_STOP"; break;
                    case 'S': reply = "MEASURE STOP"; break;
                    case 'W': reply = "WIFI_TEST STOP"; break;
                    default: break;
                }
                String text = reply == null ? "RX:" + command + "\r\n" : "MODE=" + reply + "\r\n";
                socket.getOutputStream().write(text.getBytes(StandardCharsets.US_ASCII));
              }
            } catch (SocketException closed) {
                // The app may close with our final mode ACK still in flight.
                System.out.println("TCP reset after peer close: " + closed.getMessage());
            }
            System.out.println("TCP closed");
        }
    }
}
