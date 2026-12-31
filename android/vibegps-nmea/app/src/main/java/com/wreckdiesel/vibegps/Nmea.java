package com.wreckdiesel.vibegps;

import android.location.Location;

import java.util.Calendar;
import java.util.Locale;
import java.util.TimeZone;

final class Nmea {
    private Nmea() {}

    static String sentences(Location location, int satellites, boolean haveFix) {
        Calendar utc = Calendar.getInstance(TimeZone.getTimeZone("UTC"));
        if (location != null) {
            utc.setTimeInMillis(location.getTime());
        }
        String time = String.format(Locale.US, "%02d%02d%02d.00",
                utc.get(Calendar.HOUR_OF_DAY), utc.get(Calendar.MINUTE), utc.get(Calendar.SECOND));
        String date = String.format(Locale.US, "%02d%02d%02d",
                utc.get(Calendar.DAY_OF_MONTH), utc.get(Calendar.MONTH) + 1, utc.get(Calendar.YEAR) % 100);

        String lat = "0000.0000";
        String ns = "N";
        String lon = "00000.0000";
        String ew = "E";
        String alt = "0.0";
        String knots = "0.0";
        String course = "0.0";
        String hdop = "99.9";
        int sats = Math.max(0, satellites);
        int quality = 0;
        String rmcStatus = "V";

        if (haveFix && location != null) {
            double latitude = location.getLatitude();
            double longitude = location.getLongitude();
            ns = latitude < 0 ? "S" : "N";
            ew = longitude < 0 ? "W" : "E";
            lat = toNmea(Math.abs(latitude), false);
            lon = toNmea(Math.abs(longitude), true);
            if (location.hasAltitude()) {
                alt = String.format(Locale.US, "%.1f", location.getAltitude());
            }
            if (location.hasSpeed()) {
                knots = String.format(Locale.US, "%.1f", location.getSpeed() * 1.94384449);
            }
            if (location.hasBearing()) {
                course = String.format(Locale.US, "%.1f", location.getBearing());
            }
            if (location.hasAccuracy() && location.getAccuracy() > 0f) {
                hdop = String.format(Locale.US, "%.1f", Math.max(0.5, location.getAccuracy() / 5.0));
            } else {
                hdop = "1.0";
            }
            quality = 1;
            rmcStatus = "A";
        }

        String gga = sentence(String.format(Locale.US,
                "GPGGA,%s,%s,%s,%s,%s,%d,%02d,%s,%s,M,0.0,M,,",
                time, lat, ns, lon, ew, quality, sats, hdop, alt));
        String rmc = sentence(String.format(Locale.US,
                "GPRMC,%s,%s,%s,%s,%s,%s,%s,%s,%s,,",
                time, rmcStatus, lat, ns, lon, ew, knots, course, date));
        String vtg = sentence(String.format(Locale.US,
                "GPVTG,%s,T,,M,%s,N,%.1f,K",
                course, knots, Double.parseDouble(knots) * 1.852));
        String gsa = sentence(String.format(Locale.US,
                "GPGSA,A,%d,,,,,,,,,,,,,%s,%s,1.0",
                haveFix ? 3 : 1, hdop, hdop));
        return gga + rmc + vtg + gsa;
    }

    private static String toNmea(double degrees, boolean longitude) {
        int whole = (int) degrees;
        double minutes = (degrees - whole) * 60.0;
        if (longitude) {
            return String.format(Locale.US, "%03d%07.4f", whole, minutes);
        }
        return String.format(Locale.US, "%02d%07.4f", whole, minutes);
    }

    private static String sentence(String body) {
        int checksum = 0;
        for (int i = 0; i < body.length(); i++) {
            checksum ^= body.charAt(i);
        }
        return String.format(Locale.US, "$%s*%02X\r\n", body, checksum);
    }
}
