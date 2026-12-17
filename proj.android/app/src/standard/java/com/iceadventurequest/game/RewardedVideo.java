package com.iceadventurequest.game;

// API 29 builds have no ad SDK. The map hides the video entry point.
final class RewardedVideo {
    RewardedVideo(GameActivity activity) {}
    void show() {}
    void leave() {}
    boolean privacyRequired() { return false; }
    void privacyOptions() {}
}
