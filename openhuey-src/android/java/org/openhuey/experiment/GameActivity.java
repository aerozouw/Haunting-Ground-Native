package org.openhuey.experiment;

import org.libsdl.app.SDLActivity;

/** The game itself, in a process of its own; its arguments come from MainActivity. */
public class GameActivity extends SDLActivity {
    @Override protected String[] getLibraries() { return new String[] {"SDL3", "avutil", "avcodec", "openhuey"}; }
    @Override protected String getMainSharedObject() { return "libopenhuey.so"; }
    @Override protected String[] getArguments() {
        String[] a = getIntent().getStringArrayExtra("args");
        return a != null ? a : new String[0];
    }
}
