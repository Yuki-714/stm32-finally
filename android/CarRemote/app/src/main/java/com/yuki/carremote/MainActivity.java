package com.yuki.carremote;

import android.app.Activity;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.text.InputType;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;
import android.view.inputmethod.InputMethodManager;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import java.net.Inet4Address;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.EnumMap;
import java.util.List;

public final class MainActivity extends Activity {
    private static final int BG = Color.rgb(241,245,244), INK = Color.rgb(24,48,44);
    private static final int MUTED = Color.rgb(101,122,116), GREEN = Color.rgb(20,125,107);
    private static final int PALE = Color.rgb(229,242,236), ORANGE = Color.rgb(206,73,45);
    private static final String EXPECTED_IP = "192.168.4.2";
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final List<Button> driveButtons = new ArrayList<>();
    private final EnumMap<ControlState.Mode,Button> modeButtons = new EnumMap<>(ControlState.Mode.class);
    private final ArrayDeque<String> logs = new ArrayDeque<>();
    private ConnectivityManager connectivity;
    private ConnectivityManager.NetworkCallback networkCallback;
    private CarServer server;
    private Network servingNetwork;
    private String servingAddress;
    private boolean resumed;
    private int sessionGeneration;
    private long nextGesture, activeGesture = -1;
    private Button activeButton;
    private TextView status, modeText, addressText, advice, logText, actionText;
    private EditText portInput, asciiInput;
    private Button listenButton, stopButton, asciiButton;
    private ControlState.Snapshot current;
    private boolean listening;

    private final Runnable renewTouch = new Runnable() {
        @Override public void run() {
            if (!resumed || activeGesture == -1 || server == null) return;
            server.renew(activeGesture);
            ui.postDelayed(this, 100);
        }
    };

    private final Runnable refresh = new Runnable() {
        @Override public void run() {
            if (!resumed) return;
            refreshAddress();
            ui.postDelayed(this, 2000);
        }
    };

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE
            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        connectivity = (ConnectivityManager)getSystemService(CONNECTIVITY_SERVICE);
        createScreen();
        networkCallback = new ConnectivityManager.NetworkCallback() {
            @Override public void onLinkPropertiesChanged(Network network, LinkProperties properties) {
                ui.post(() -> { if (resumed) refreshAddress(); });
            }
            @Override public void onLost(Network network) {
                ui.post(() -> {
                    if (network.equals(servingNetwork)) {
                        shutdown("Wi-Fi 已断开，遥控已结束"); refreshAddress();
                    }
                });
            }
        };
        connectivity.registerNetworkCallback(new NetworkRequest.Builder()
            .addTransportType(NetworkCapabilities.TRANSPORT_WIFI).build(), networkCallback);
    }

    private void createScreen() {
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true); scroll.setBackgroundColor(BG);
        LinearLayout root = column();
        root.setPadding(dp(20), dp(16), dp(20), dp(20));
        scroll.addView(root);
        scroll.setOnApplyWindowInsetsListener((v, insets) -> {
            // Android 15 enforces edge-to-edge; keep controls outside system bars/cutouts.
            if (android.os.Build.VERSION.SDK_INT >= 30) {
                android.graphics.Insets bars = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                v.setPadding(bars.left, bars.top, bars.right, bars.bottom);
            } else {
                v.setPadding(insets.getSystemWindowInsetLeft(), insets.getSystemWindowInsetTop(),
                    insets.getSystemWindowInsetRight(), insets.getSystemWindowInsetBottom());
            }
            return insets;
        });
        setContentView(scroll);
        text(root, "CAR REMOTE  /  WI-FI", 11, GREEN, true);
        text(root, "小车遥控", 30, INK, true);
        text(root, "按住行驶，松手停车", 14, MUTED, false);

        LinearLayout connect = card(root);
        status = text(connect, "●  未连接", 17, MUTED, true);
        addressText = text(connect, "正在读取 Wi-Fi 地址…", 13, INK, false);
        advice = text(connect, "", 12, MUTED, false);
        LinearLayout connectionRow = row(); connect.addView(connectionRow);
        portInput = new EditText(this);
        portInput.setText("8080"); portInput.setTextSize(16); portInput.setTextColor(INK);
        portInput.setInputType(InputType.TYPE_CLASS_NUMBER); portInput.setSingleLine(true);
        portInput.setContentDescription("TCP 监听端口，默认 8080");
        connectionRow.addView(portInput, new LinearLayout.LayoutParams(dp(88), dp(48)));
        listenButton = button("启动监听", GREEN, Color.WHITE);
        connectionRow.addView(listenButton, weighted(48));
        listenButton.setOnClickListener(v -> {
            if (server != null) shutdown("监听已关闭"); else startListening();
        });
        Button wifi = button("打开 Wi-Fi 设置", PALE, GREEN);
        connectionRow.addView(wifi, weighted(48));
        wifi.setOnClickListener(v -> startActivity(new Intent(Settings.ACTION_WIFI_SETTINGS)));

        LinearLayout remote = card(root);
        LinearLayout title = row(); remote.addView(title);
        TextView heading = text(title, "方向控制", 18, INK, true);
        heading.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1));
        actionText = text(title, "等待连接", 12, MUTED, false);
        text(remote, "前进 / 后退 · 左右平移 · 原地旋转", 12, MUTED, false);
        LinearLayout top = row(); remote.addView(top);
        spacer(top); direction(top, "↑\n前进", '2'); spacer(top);
        LinearLayout middle = row(); remote.addView(middle);
        direction(middle, "←\n左平移", '4');
        stopButton = button("■\n停车", ORANGE, Color.WHITE);
        stopButton.setTextSize(18); middle.addView(stopButton, weighted(76));
        stopButton.setOnClickListener(v -> {
            clearTouch(); if (server != null) server.emergencyStop();
        });
        direction(middle, "→\n右平移", '6');
        LinearLayout bottom = row(); remote.addView(bottom);
        direction(bottom, "↶\n左转", '1'); direction(bottom, "↓\n后退", '8');
        direction(bottom, "↷\n右转", '3');
        text(remote, "运动键仅在手动模式可用；停车键在所有模式可用。", 12, MUTED, false);

        LinearLayout modes = card(root);
        text(modes, "行驶模式", 18, INK, true);
        modeText = text(modes, "当前模式：等待连接", 13, MUTED, false);
        LinearLayout modes1 = row(), modes2 = row(); modes.addView(modes1); modes.addView(modes2);
        modeButton(modes1, ControlState.Mode.MANUAL);
        modeButton(modes1, ControlState.Mode.TRACK);
        modeButton(modes1, ControlState.Mode.FOLLOW);
        modeButton(modes2, ControlState.Mode.AVOID);
        modeButton(modes2, ControlState.Mode.AVOID_STOP);
        modeButton(modes2, ControlState.Mode.MEASURE);

        LinearLayout debug = card(root);
        Button expand = button("ASCII 调试与通信记录  ▾", PALE, GREEN);
        debug.addView(expand, new LinearLayout.LayoutParams(-1, dp(44)));
        LinearLayout debugBody = column(); debug.addView(debugBody); debugBody.setVisibility(View.GONE);
        text(debugBody, "单字符原协议：2/8/4/6/1/3/0 · M/T/F/A/P/S/W", 11, MUTED, false);
        LinearLayout asciiRow = row(); debugBody.addView(asciiRow);
        asciiInput = new EditText(this); asciiInput.setSingleLine(true);
        asciiInput.setHint("输入一个 ASCII 指令"); asciiInput.setTextSize(14);
        asciiInput.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS);
        asciiRow.addView(asciiInput, new LinearLayout.LayoutParams(0, dp(48), 1));
        asciiButton = button("发送", GREEN, Color.WHITE);
        asciiRow.addView(asciiButton, new LinearLayout.LayoutParams(dp(80), dp(48)));
        asciiButton.setOnClickListener(v -> sendAscii());
        text(debugBody, "调试栏只发一次；动作最多保持车端设定的 1 秒。", 11, MUTED, false);
        logText = text(debugBody, "暂无记录", 11, MUTED, false);
        logText.setTypeface(Typeface.MONOSPACE); logText.setTextIsSelectable(true);
        expand.setOnClickListener(v -> {
            boolean show = debugBody.getVisibility() != View.VISIBLE;
            debugBody.setVisibility(show ? View.VISIBLE : View.GONE);
            expand.setText(show ? "ASCII 调试与通信记录  ▴" : "ASCII 调试与通信记录  ▾");
        });
        text(root, "连接 ESP01_CAR 后保留此 Wi-Fi，即使提示无法上网。\n离开 App 将停车并关闭监听；原调试助手仍可按原协议使用。", 12, MUTED, false);
        updateControls();
    }

    private void direction(LinearLayout row, String label, char command) {
        Button button = button(label, PALE, GREEN); button.setTextSize(17);
        row.addView(button, weighted(76)); driveButtons.add(button);
        button.setOnTouchListener((view, event) -> {
            switch (event.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    if (activeButton != null || server == null) return true;
                    long gesture = ++nextGesture;
                    if (server.begin(command, gesture)) {
                        activeGesture = gesture; activeButton = button; view.setPressed(true);
                        ui.post(renewTouch);
                        view.getParent().requestDisallowInterceptTouchEvent(true);
                    }
                    return true;
                case MotionEvent.ACTION_MOVE:
                    if (activeButton == button && (event.getX() < 0 || event.getX() > view.getWidth()
                        || event.getY() < 0 || event.getY() > view.getHeight())) releaseTouch();
                    return true;
                case MotionEvent.ACTION_POINTER_UP:
                    // A multi-touch gesture never hands control to another finger.
                    releaseTouch(); return true;
                case MotionEvent.ACTION_UP:
                    if (activeButton == button) releaseTouch();
                    view.performClick(); return true;
                case MotionEvent.ACTION_CANCEL:
                    if (activeButton == button) releaseTouch(); return true;
                default: return true;
            }
        });
    }

    private void modeButton(LinearLayout row, ControlState.Mode mode) {
        Button button = button(mode.label, PALE, GREEN);
        row.addView(button, weighted(48)); modeButtons.put(mode, button);
        button.setOnClickListener(v -> { clearTouch(); if (server != null) server.select(mode); });
    }

    private void startListening() {
        WifiAddress wifi = wifiAddress();
        if (wifi == null) { toast("请先在 Wi-Fi 设置中连接 ESP01_CAR"); return; }
        int port;
        try { port = Integer.parseInt(portInput.getText().toString()); }
        catch (NumberFormatException e) { toast("请输入有效端口，默认 8080"); return; }
        if (port < 1 || port > 65535) { toast("端口必须为 1~65535"); return; }
        hideKeyboard();
        getPreferences(0).edit().putInt("port", port).apply();
        int generation = ++sessionGeneration;
        server = new CarServer(new CarServer.Listener() {
            @Override public void onState(boolean active, ControlState.Snapshot state, String detail) {
                ui.post(() -> {
                    if (generation != sessionGeneration || !resumed) return;
                    listening = active; current = state;
                    if (active) {
                        status.setText(state.connected ? "●  小车已连接" : "●  监听中，等待小车");
                        status.setTextColor(state.connected ? GREEN : MUTED);
                    } else {
                        ++sessionGeneration; current = null;
                        status.setText("●  " + detail); status.setTextColor(MUTED);
                        server = null; servingNetwork = null; servingAddress = null; clearTouch();
                        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                    }
                    updateControls();
                });
            }
            @Override public void onLog(String line) {
                ui.post(() -> { if (generation == sessionGeneration) appendLog(line); });
            }
        });
        servingNetwork = wifi.network;
        servingAddress = wifi.address;
        server.start(wifi.address, port);
        status.setText("●  正在启动监听…");
        listenButton.setText("关闭监听"); portInput.setEnabled(false);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    private void shutdown(String reason) {
        clearTouch(); ++sessionGeneration;
        CarServer previous = server; server = null; servingNetwork = null; servingAddress = null;
        if (previous != null) previous.stop();
        listening = false; current = null;
        status.setText("●  " + reason); status.setTextColor(MUTED);
        getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        appendLog(reason); updateControls();
    }

    private void clearTouch() {
        ui.removeCallbacks(renewTouch);
        if (activeButton != null) {
            activeButton.setPressed(false);
            activeButton.getParent().requestDisallowInterceptTouchEvent(false);
        }
        activeButton = null; activeGesture = -1;
    }
    private void releaseTouch() {
        long gesture = activeGesture; clearTouch();
        if (server != null && gesture != -1) server.release(gesture);
    }

    private void updateControls() {
        boolean connected = current != null && current.connected;
        boolean canDrive = connected && current.canDrive();
        for (Button button : driveButtons) {
            button.setEnabled(canDrive); button.setAlpha(canDrive ? 1f : .4f);
        }
        stopButton.setEnabled(connected); stopButton.setAlpha(connected ? 1f : .45f);
        asciiButton.setEnabled(connected);
        listenButton.setText(server == null ? "启动监听" : "关闭监听");
        portInput.setEnabled(server == null);
        for (ControlState.Mode mode : modeButtons.keySet()) {
            Button button = modeButtons.get(mode); button.setEnabled(connected);
            boolean selected = connected && current.confirmed == mode && current.requested == mode;
            button.setBackgroundTintList(ColorStateList.valueOf(selected ? GREEN : PALE));
            button.setTextColor(selected ? Color.WHITE : GREEN);
        }
        if (!connected) {
            modeText.setText("当前模式：等待连接"); actionText.setText("等待连接"); clearTouch();
        } else {
            boolean confirmed = current.confirmed == current.requested;
            modeText.setText(confirmed ? "当前模式：" + current.confirmed.label
                : "等待小车确认：" + current.requested.label + "（无回执可重按模式键）");
            actionText.setText(!canDrive ? "请切回手动遥控" : current.motion == 0 ? "已松开方向键" : "按住行驶中");
            if (!canDrive) clearTouch();
        }
    }

    private void sendAscii() {
        String input = asciiInput.getText().toString().trim();
        if (input.length() != 1 || server == null || !server.sendAscii(input.charAt(0))) {
            toast("请发送表中的单个指令；运动指令需先切回手动模式"); return;
        }
        clearTouch(); appendLog("ASCII 单次发送 " + input); hideKeyboard();
    }

    private static final class WifiAddress {
        final Network network; final String address;
        WifiAddress(Network network, String address) { this.network = network; this.address = address; }
    }
    private WifiAddress wifiAddress() {
        WifiAddress candidate = null;
        for (Network network : connectivity.getAllNetworks()) {
            NetworkCapabilities capabilities = connectivity.getNetworkCapabilities(network);
            LinkProperties properties = connectivity.getLinkProperties(network);
            if (capabilities == null || properties == null
                || !capabilities.hasTransport(NetworkCapabilities.TRANSPORT_WIFI)) continue;
            for (LinkAddress address : properties.getLinkAddresses()) {
                if (!(address.getAddress() instanceof Inet4Address)) continue;
                String ip = address.getAddress().getHostAddress();
                WifiAddress found = new WifiAddress(network, ip);
                if (ip.startsWith("192.168.4.")) return found;
                candidate = found;
            }
        }
        return candidate;
    }
    private void refreshAddress() {
        WifiAddress wifi = wifiAddress();
        addressText.setText(wifi == null ? "Wi-Fi 地址：未连接" : "手机 Wi-Fi IP：" + wifi.address);
        if (wifi == null) {
            advice.setText("先连接 ESP01_CAR，密码 12345678，再启动监听。"); advice.setTextColor(MUTED);
        } else if (!EXPECTED_IP.equals(wifi.address)) {
            advice.setText("地址与车端配置不匹配。车端固定连接 192.168.4.2:8080；可在此热点的高级设置中配置静态 IP，详见使用说明。");
            advice.setTextColor(ORANGE);
        } else {
            advice.setText("地址匹配。默认监听 8080，请先关闭其他 TCP 调试助手的监听。"); advice.setTextColor(GREEN);
        }
        if (servingNetwork != null && (wifi == null || !servingNetwork.equals(wifi.network)
            || !wifi.address.equals(servingAddress)))
            shutdown("Wi-Fi 已切换，遥控已结束");
    }

    private void appendLog(String line) {
        if (line.length() > 220) line = line.substring(0, 220) + "…";
        logs.addLast(line); while (logs.size() > 36) logs.removeFirst();
        StringBuilder text = new StringBuilder();
        for (String log : logs) { if (text.length() > 0) text.append('\n'); text.append(log); }
        logText.setText(text.toString());
    }
    private void hideKeyboard() {
        View focus = getCurrentFocus();
        if (focus != null) ((InputMethodManager)getSystemService(INPUT_METHOD_SERVICE))
            .hideSoftInputFromWindow(focus.getWindowToken(), 0);
        portInput.clearFocus(); asciiInput.clearFocus();
    }
    private void toast(String text) { Toast.makeText(this, text, Toast.LENGTH_LONG).show(); }

    @Override protected void onResume() {
        super.onResume(); resumed = true;
        portInput.setText(String.valueOf(getPreferences(0).getInt("port", 8080)));
        ui.post(refresh);
    }
    @Override protected void onPause() {
        resumed = false; ui.removeCallbacks(refresh);
        shutdown("已暂停，请重新启动监听"); super.onPause();
    }
    @Override protected void onDestroy() {
        if (networkCallback != null) connectivity.unregisterNetworkCallback(networkCallback);
        super.onDestroy();
    }

    private int dp(int value) { return Math.round(value * getResources().getDisplayMetrics().density); }
    private LinearLayout column() {
        LinearLayout view = new LinearLayout(this); view.setOrientation(LinearLayout.VERTICAL); return view;
    }
    private LinearLayout row() {
        LinearLayout view = new LinearLayout(this); view.setGravity(Gravity.CENTER_VERTICAL); return view;
    }
    private LinearLayout card(LinearLayout parent) {
        LinearLayout view = column(); view.setPadding(dp(14),dp(14),dp(14),dp(14));
        GradientDrawable background = new GradientDrawable(); background.setColor(Color.WHITE);
        background.setCornerRadius(dp(20)); view.setBackground(background);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(-1,-2); params.topMargin = dp(16);
        parent.addView(view,params); return view;
    }
    private TextView text(LinearLayout parent, String value, int size, int color, boolean bold) {
        TextView view = new TextView(this); view.setText(value); view.setTextSize(size); view.setTextColor(color);
        view.setPadding(0,dp(3),0,dp(5)); if (bold) view.setTypeface(null,Typeface.BOLD);
        parent.addView(view); return view;
    }
    private Button button(String label, int background, int foreground) {
        Button view = new Button(this); view.setText(label); view.setAllCaps(false); view.setTextSize(13);
        view.setMinWidth(0); view.setMinimumWidth(0); view.setPadding(dp(3),0,dp(3),0);
        view.setTextColor(foreground); view.setBackgroundTintList(ColorStateList.valueOf(background));
        return view;
    }
    private LinearLayout.LayoutParams weighted(int height) {
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(0,dp(height),1);
        params.setMargins(dp(3),dp(3),dp(3),dp(3)); return params;
    }
    private void spacer(LinearLayout row) { row.addView(new View(this), weighted(76)); }
}
