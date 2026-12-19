package org.huxerui.lib.googlemap;

import com.google.android.gms.maps.CameraUpdate;
import com.google.android.gms.maps.CameraUpdateFactory;
import com.google.android.gms.maps.GoogleMap;
import com.google.android.gms.maps.UiSettings;
import com.google.android.gms.maps.model.CameraPosition;
import com.google.android.gms.maps.model.LatLng;
import com.google.android.gms.maps.model.LatLngBounds;
import com.google.android.gms.maps.model.Marker;
import com.google.android.gms.maps.model.MarkerOptions;
import com.google.android.gms.maps.model.Polyline;
import com.google.android.gms.maps.model.PolylineOptions;

import org.huxerui.PlatformPayload;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;

final class MapScene {
    private final GoogleMap map;
    private final float density;
    private final Map<String, Marker> markers = new HashMap<>();
    private final Map<String, Polyline> lines = new HashMap<>();
    private PlatformPayload previous;
    private int left;
    private int top;
    private int right;
    private int bottom;

    MapScene(GoogleMap map, float density) {
        this.map = map;
        this.density = density;
    }

    static PlatformPayload object(Object... pairs) {
        Map<String, PlatformPayload> fields = new HashMap<>();
        for (int i = 0; i < pairs.length; i += 2) {
            fields.put((String) pairs[i], (PlatformPayload) pairs[i + 1]);
        }
        return PlatformPayload.object(fields);
    }

    static PlatformPayload point(LatLng position) {
        return object(
                "latitude", PlatformPayload.doubleValue(position.latitude),
                "longitude", PlatformPayload.doubleValue(position.longitude));
    }

    PlatformPayload viewport() {
        CameraPosition camera = map.getCameraPosition();
        LatLngBounds bounds = map.getProjection().getVisibleRegion().latLngBounds;
        return object(
                "camera", object(
                        "target", point(camera.target),
                        "zoom", PlatformPayload.doubleValue(camera.zoom),
                        "bearing", PlatformPayload.doubleValue(camera.bearing),
                        "tilt", PlatformPayload.doubleValue(camera.tilt)),
                "southwest", point(bounds.southwest),
                "northeast", point(bounds.northeast));
    }

    private static double number(PlatformPayload value, String name) {
        return value.requireField(name).requireDouble();
    }

    private static boolean flag(PlatformPayload value, String name) {
        return value.requireField(name).requireBoolean();
    }

    private static LatLng position(PlatformPayload value) {
        return new LatLng(number(value, "latitude"), number(value, "longitude"));
    }

    private int pixels(PlatformPayload value, String name) {
        return Math.round((float) (number(value, name) * density));
    }

    private boolean changed(PlatformPayload value, String key) {
        return previous == null || !value.requireField(key).equals(previous.requireField(key));
    }

    private static int mapType(String type) {
        switch (type) {
            case "satellite": return GoogleMap.MAP_TYPE_SATELLITE;
            case "hybrid": return GoogleMap.MAP_TYPE_HYBRID;
            case "terrain": return GoogleMap.MAP_TYPE_TERRAIN;
            case "none": return GoogleMap.MAP_TYPE_NONE;
            default: return GoogleMap.MAP_TYPE_NORMAL;
        }
    }

    void apply(PlatformPayload options) {
        if (changed(options, "type")) {
            map.setMapType(mapType(options.requireField("type").requireString()));
        }
        if (changed(options, "traffic")) {
            map.setTrafficEnabled(flag(options, "traffic"));
        }
        if (changed(options, "padding")) {
            PlatformPayload padding = options.requireField("padding");
            left = pixels(padding, "left");
            top = pixels(padding, "top");
            right = pixels(padding, "right");
            bottom = pixels(padding, "bottom");
            map.setPadding(left, top, right, bottom);
        }
        UiSettings settings = map.getUiSettings();
        if (changed(options, "compass")) {
            settings.setCompassEnabled(flag(options, "compass"));
        }
        if (changed(options, "gestures")) {
            PlatformPayload gestures = options.requireField("gestures");
            settings.setScrollGesturesEnabled(flag(gestures, "scroll"));
            settings.setZoomGesturesEnabled(flag(gestures, "zoom"));
            settings.setRotateGesturesEnabled(flag(gestures, "rotate"));
            settings.setTiltGesturesEnabled(flag(gestures, "tilt"));
        }
        if (changed(options, "markers")) {
            updateMarkers(options.requireField("markers"));
        }
        if (changed(options, "polylines")) {
            updateLines(options.requireField("polylines"));
        }
        previous = options;
    }

    private static Map<String, PlatformPayload> byId(PlatformPayload collection) {
        Map<String, PlatformPayload> result = new HashMap<>();
        for (PlatformPayload value : collection.elements()) {
            result.put(value.requireField("id").requireString(), value);
        }
        return result;
    }

    private void updateMarkers(PlatformPayload values) {
        Map<String, PlatformPayload> next = byId(values);
        Iterator<Map.Entry<String, Marker>> it = markers.entrySet().iterator();
        while (it.hasNext()) {
            Map.Entry<String, Marker> entry = it.next();
            if (!next.containsKey(entry.getKey())) {
                entry.getValue().remove();
                it.remove();
            }
        }
        for (Map.Entry<String, PlatformPayload> entry : next.entrySet()) {
            String id = entry.getKey();
            PlatformPayload value = entry.getValue();
            LatLng location = position(value.requireField("position"));
            String title = value.requireField("title").requireString();
            String snippet = value.requireField("snippet").requireString();
            Marker marker = markers.get(id);
            if (marker == null) {
                marker = map.addMarker(new MarkerOptions().position(location).title(title).snippet(snippet));
                if (marker == null) {
                    throw new IllegalStateException("Cannot create marker");
                }
                marker.setTag(id);
                markers.put(id, marker);
            } else {
                marker.setPosition(location);
                marker.setTitle(title);
                marker.setSnippet(snippet);
            }
        }
    }

    private void updateLines(PlatformPayload values) {
        Map<String, PlatformPayload> next = byId(values);
        Iterator<Map.Entry<String, Polyline>> it = lines.entrySet().iterator();
        while (it.hasNext()) {
            Map.Entry<String, Polyline> entry = it.next();
            if (!next.containsKey(entry.getKey())) {
                entry.getValue().remove();
                it.remove();
            }
        }
        for (Map.Entry<String, PlatformPayload> entry : next.entrySet()) {
            PlatformPayload value = entry.getValue();
            List<LatLng> points = new ArrayList<>();
            for (PlatformPayload point : value.requireField("points").elements()) {
                points.add(position(point));
            }
            float width = (float) number(value, "width") * density;
            int color = (int) value.requireField("color").requireInt64();
            Polyline line = lines.get(entry.getKey());
            if (line == null) {
                lines.put(entry.getKey(), map.addPolyline(new PolylineOptions().addAll(points).width(width).color(color)));
            } else {
                line.setPoints(points);
                line.setWidth(width);
                line.setColor(color);
            }
        }
    }

    boolean hasViewport(int width, int height) {
        return width > (long) left + right && height > (long) top + bottom;
    }

    void command(String method, PlatformPayload args, int width, int height) {
        if ("stop".equals(method)) {
            map.stopAnimation();
            return;
        }
        CameraUpdate update;
        if ("zoomBy".equals(method)) {
            update = CameraUpdateFactory.zoomBy((float) args.requireDouble());
        } else if ("bounds".equals(args.requireField("kind").requireString())) {
            int margin = pixels(args, "margin");
            if (2L * margin >= width - (long) left - right || 2L * margin >= height - (long) top - bottom) {
                throw new IllegalArgumentException("Not enough space for the requested margin");
            }
            LatLngBounds bounds = new LatLngBounds(
                    new LatLng(number(args, "south"), number(args, "west")),
                    new LatLng(number(args, "north"), number(args, "east")));
            update = CameraUpdateFactory.newLatLngBounds(bounds, margin);
        } else {
            update = CameraUpdateFactory.newCameraPosition(new CameraPosition(
                    position(args), (float) number(args, "zoom"), (float) number(args, "tilt"),
                    (float) number(args, "bearing")));
        }
        if ("animate".equals(method)) {
            map.animateCamera(update);
        } else {
            map.moveCamera(update);
        }
    }

    void onLoaded(GoogleMap.OnMapLoadedCallback callback) {
        map.setOnMapLoadedCallback(callback);
    }

    void close() {
        map.setOnCameraIdleListener(null);
        map.setOnMapLoadedCallback(null);
        map.setOnMarkerClickListener(null);
        map.setOnMapClickListener(null);
        map.setOnMapLongClickListener(null);
        markers.clear();
        lines.clear();
    }
}
