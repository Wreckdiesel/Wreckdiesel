package com.wreckdiesel.vibegps;

final class ShareState {
    static volatile boolean running;
    static volatile boolean haveFix;
    static volatile boolean listening;
    static volatile boolean connected;
    static volatile boolean sending;
    static volatile int satellites;
    static volatile String phoneName = "";
    static volatile String detail = "Waiting for GPS";
    static volatile String bluetooth = "Bluetooth idle";

    private ShareState() {}
}
