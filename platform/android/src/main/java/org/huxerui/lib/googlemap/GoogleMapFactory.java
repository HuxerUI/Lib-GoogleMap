package org.huxerui.lib.googlemap;

import android.app.Activity;
import android.app.Application;
import android.content.ComponentCallbacks;
import android.content.Context;
import android.content.ContextWrapper;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.os.Bundle;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;

import com.google.android.gms.common.ConnectionResult;
import com.google.android.gms.common.GoogleApiAvailability;
import com.google.android.gms.maps.GoogleMap;
import com.google.android.gms.maps.GoogleMapOptions;
import com.google.android.gms.maps.MapView;

import org.huxerui.HuxerUIPlatformChannel;
import org.huxerui.HuxerUIPlatformView;
import org.huxerui.PlatformPayload;

/** Creates an Android map session for each mounted HuxerUI GoogleMap view. */
public final class GoogleMapFactory implements HuxerUIPlatformView.Factory {
    /**
     * Creates the host view and starts asynchronous initialization on the UI thread.
     *
     * @param context Host context that provides the owning activity.
     * @param properties Initial map options encoded by the C++ adapter.
     * @param events Channel for map events and synchronous marker tap results.
     * @return A session that owns the view and its lifecycle callbacks until disposal.
     */
    @Override
    public HuxerUIPlatformView create(
            Context context, PlatformPayload properties, HuxerUIPlatformChannel.Events events) {
        Session session = new Session(context, events);
        session.update(properties);
        return session;
    }

    private static Activity activityOf(Context context) {
        while (context instanceof ContextWrapper) {
            if (context instanceof Activity) {
                return (Activity) context;
            }
            Context base = ((ContextWrapper) context).getBaseContext();
            if (base == context) {
                break;
            }
            context = base;
        }
        return null;
    }

    private static final class Session implements HuxerUIPlatformView, Application.ActivityLifecycleCallbacks,
            ComponentCallbacks, View.OnAttachStateChangeListener {
        private final FrameLayout host;
        private final HuxerUIPlatformChannel.Events events;
        private final Activity owner;
        private PlatformPayload options;
        private MapView view;
        private MapScene scene;
        private int generation;
        private boolean started;
        private boolean resumed;
        private boolean initialized;
        private boolean ready;
        private boolean rendered;
        private boolean sentLoaded;
        private boolean disposed;
        private boolean failed;

        Session(Context context, HuxerUIPlatformChannel.Events events) {
            host = new FrameLayout(context);
            host.setId(View.generateViewId());
            this.events = events;
            owner = activityOf(context);
            host.addOnAttachStateChangeListener(this);
            if (owner != null) {
                owner.getApplication().registerActivityLifecycleCallbacks(this);
                owner.getApplication().registerComponentCallbacks(this);
            }
        }

        @Override
        public View getView() {
            return host;
        }

        // Delay events until HuxerUI has installed the bindings. A replacement invalidates older work.
        private void post(Runnable action) {
            int current = generation;
            host.post(() -> {
                if (!disposed && generation == current) {
                    action.run();
                }
            });
        }

        private void error(String code, String message) {
            post(() -> events.emit("failed", MapScene.object(
                    "code", PlatformPayload.string(code), "message", PlatformPayload.string(message))));
        }

        private void fail(String code, String message) {
            releaseMap();
            failed = true;
            TextView label = new TextView(host.getContext());
            label.setText(message);
            host.addView(label);
            post(this::sendAvailability);
            error(code, message);
        }

        private void createMap() throws PackageManager.NameNotFoundException {
            if (owner == null) {
                fail("initializationFailed", "Google Maps requires an Activity.");
                return;
            }
            Bundle metadata = owner.getPackageManager()
                    .getApplicationInfo(owner.getPackageName(), PackageManager.GET_META_DATA).metaData;
            String key = metadata == null ? null : metadata.getString("com.google.android.geo.API_KEY");
            if (key == null || key.trim().isEmpty() || key.startsWith("YOUR_")) {
                fail("missingApiKey", "Configure the Google Maps Android API key.");
                return;
            }
            int status = GoogleApiAvailability.getInstance().isGooglePlayServicesAvailable(owner);
            if (status != ConnectionResult.SUCCESS) {
                fail("playServicesUnavailable", "Google Play services are unavailable (" + status + ").");
                return;
            }

            GoogleMapOptions setup = new GoogleMapOptions();
            String id = options.requireField("androidId").requireString();
            if (!id.isEmpty()) {
                setup.mapId(id);
            }
            MapView current = new MapView(owner, setup);
            view = current;
            current.onCreate(null);
            current.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
                if (view == current) {
                    post(this::updateReadiness);
                }
            });
            host.addView(current, new FrameLayout.LayoutParams(-1, -1));
            if (host.isAttachedToWindow()) {
                resume();
            }
            current.getMapAsync(map -> {
                if (disposed || view != current) {
                    return;
                }
                try {
                    bind(map, current);
                    post(this::updateReadiness);
                } catch (RuntimeException | LinkageError failure) {
                    fail("initializationFailed", "Could not initialize Google Maps.");
                }
            });
        }

        private void bind(GoogleMap map, MapView current) {
            MapScene bound = new MapScene(map, host.getResources().getDisplayMetrics().density);
            scene = bound;
            bound.apply(options);
            map.setOnMapClickListener(point -> {
                if (ready && current == view) {
                    events.emit("clicked", MapScene.point(point));
                }
            });
            map.setOnMapLongClickListener(point -> {
                if (ready && current == view) {
                    events.emit("longPressed", MapScene.point(point));
                }
            });
            map.setOnMarkerClickListener(marker -> {
                if (!ready || current != view || !(marker.getTag() instanceof String)) {
                    return false;
                }
                PlatformPayload result = events.emit("markerClicked", PlatformPayload.string((String) marker.getTag()));
                return result != null && !result.isNull() && result.requireBoolean();
            });
            map.setOnCameraIdleListener(() -> {
                if (ready && view == current) {
                    events.emit("cameraIdle", bound.viewport());
                }
            });
        }

        @Override
        public void update(PlatformPayload value) {
            if (disposed) {
                return;
            }
            boolean replace = options == null
                    || !options.requireField("androidId").equals(value.requireField("androidId"));
            options = value;
            try {
                if (replace) {
                    releaseMap();
                    failed = false;
                    post(this::sendAvailability);
                    createMap();
                } else if (!failed && scene != null) {
                    scene.apply(value);
                    post(this::updateReadiness);
                }
            } catch (Exception | LinkageError failure) {
                fail("initializationFailed", "Could not configure Google Maps.");
            }
        }

        private void sendAvailability() {
            events.emit("availability", PlatformPayload.booleanValue(ready));
        }

        private void updateReadiness() {
            boolean available = scene != null && resumed && view.isAttachedToWindow()
                    && scene.hasViewport(view.getWidth(), view.getHeight());
            if (ready == available) {
                return;
            }
            ready = available;
            if (ready && !initialized) {
                initialized = true;
                execute("move", options.requireField("initialCamera"));
                MapScene current = scene;
                current.onLoaded(() -> {
                    if (scene == current) {
                        rendered = true;
                        post(this::notifyLoaded);
                    }
                });
                sendAvailability();
                events.emit("ready");
            } else {
                sendAvailability();
            }
            notifyLoaded();
        }

        private void notifyLoaded() {
            if (ready && rendered && !sentLoaded) {
                sentLoaded = true;
                events.emit("loaded");
            }
        }

        private void execute(String method, PlatformPayload arguments) {
            try {
                scene.command(method, arguments, view.getWidth(), view.getHeight());
            } catch (RuntimeException failure) {
                error("cameraUpdateFailed", "The requested camera does not fit the current viewport.");
            }
        }

        @Override
        public HuxerUIPlatformChannel.Cancellation invoke(
                String method, PlatformPayload arguments, HuxerUIPlatformChannel.Result result) {
            if ("sync".equals(method)) {
                post(this::sendAvailability);
            } else if (!ready || disposed) {
                error("cameraUpdateFailed", "Google Maps is not ready.");
            } else {
                execute(method, arguments);
            }
            result.complete(PlatformPayload.nullValue());
            return null;
        }

        private void start() {
            if (!started && view != null) {
                view.onStart();
                started = true;
            }
        }

        private void resume() {
            start();
            if (!resumed && view != null) {
                view.onResume();
                resumed = true;
                post(this::updateReadiness);
            }
        }

        private void pause() {
            if (resumed) {
                resumed = false;
                view.onPause();
                updateReadiness();
            }
        }

        private void stop() {
            pause();
            if (started) {
                started = false;
                view.onStop();
            }
        }

        private void releaseMap() {
            generation++;
            ready = false;
            initialized = false;
            rendered = false;
            sentLoaded = false;
            if (scene != null) {
                scene.close();
                scene = null;
            }
            stop();
            if (view != null) {
                view.onDestroy();
                view = null;
            }
            host.removeAllViews();
        }

        @Override
        public void dispose() {
            if (disposed) {
                return;
            }
            disposed = true;
            host.removeOnAttachStateChangeListener(this);
            if (owner != null) {
                owner.getApplication().unregisterActivityLifecycleCallbacks(this);
                owner.getApplication().unregisterComponentCallbacks(this);
            }
            releaseMap();
            options = null;
        }

        @Override
        public void onViewAttachedToWindow(View hostView) {
            resume();
        }

        @Override
        public void onViewDetachedFromWindow(View hostView) {
            stop();
        }

        @Override
        public void onActivityStarted(Activity activity) {
            if (activity == owner && host.isAttachedToWindow()) {
                start();
            }
        }

        @Override
        public void onActivityResumed(Activity activity) {
            if (activity == owner && host.isAttachedToWindow()) {
                resume();
            }
        }

        @Override
        public void onActivityPaused(Activity activity) {
            if (activity == owner) {
                pause();
            }
        }

        @Override
        public void onActivityStopped(Activity activity) {
            if (activity == owner) {
                stop();
            }
        }

        @Override
        public void onActivityDestroyed(Activity activity) {
            if (activity == owner) {
                dispose();
            }
        }

        @Override
        public void onActivityCreated(Activity activity, Bundle savedInstanceState) {}

        @Override
        public void onActivitySaveInstanceState(Activity activity, Bundle outState) {
            if (activity == owner && view != null) {
                Bundle mapState = new Bundle();
                view.onSaveInstanceState(mapState);
                outState.putBundle("org.huxerui.lib.googlemap." + host.getId(), mapState);
            }
        }

        @Override
        public void onConfigurationChanged(Configuration config) {}

        @Override
        public void onLowMemory() {
            if (view != null) {
                view.onLowMemory();
            }
        }
    }
}
