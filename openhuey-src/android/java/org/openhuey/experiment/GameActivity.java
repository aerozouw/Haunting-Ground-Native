package org.openhuey.experiment;

import android.os.Bundle;
import android.view.Display;
import android.view.WindowManager;

import org.libsdl.app.SDLActivity;

/** The game itself, in a process of its own; its arguments come from MainActivity. */
public class GameActivity extends SDLActivity {
    /** The screen asked to run at the most pictures a second that 60 goes into: the game's then all
     * last alike (at 90 or 144 they can't). */
    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        Display screen = getWindowManager().getDefaultDisplay();
        Display.Mode now = screen.getMode(), best = null;
        for (Display.Mode m : screen.getSupportedModes()) {
            int hz = Math.round(m.getRefreshRate());
            if (m.getPhysicalWidth() == now.getPhysicalWidth() && m.getPhysicalHeight() == now.getPhysicalHeight()
                    && hz % 60 == 0 && hz <= 120 && (best == null || m.getRefreshRate() > best.getRefreshRate())) {
                best = m;
            }
        }
        if (best != null) {
            WindowManager.LayoutParams p = getWindow().getAttributes();
            p.preferredDisplayModeId = best.getModeId();
            getWindow().setAttributes(p);
        }
    }

    @Override protected String[] getLibraries() { return new String[] {"SDL3", "avutil", "avcodec", "openhuey"}; }
    @Override protected String getMainSharedObject() { return "libopenhuey.so"; }
    @Override protected String[] getArguments() {
        String[] a = getIntent().getStringArrayExtra("args");
        return a != null ? a : new String[0];
    }
}
