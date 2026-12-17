package com.iceadventurequest.game;

import com.google.android.gms.ads.*;
import com.google.android.gms.ads.rewarded.*;
import com.google.android.ump.*;

final class RewardedVideo {
    private final GameActivity activity;
    private boolean busy;
    private int requestId;
    private volatile boolean privacyRequired;

    RewardedVideo(GameActivity activity) {
        this.activity = activity;
    }

    void show() {
        if (busy) return;
        busy = true;
        activity.status(1);
        int request = ++requestId;
        if (BuildConfig.DEBUG) initializeAds(request);
        else requestConsent(request);
    }

    void leave() {
        ++requestId;
        busy = false;
    }

    boolean privacyRequired() { return privacyRequired; }

    void privacyOptions() {
        UserMessagingPlatform.showPrivacyOptionsForm(activity, error -> {
            if (error != null) activity.status(2);
        });
    }

    private boolean current(int request) {
        return activity.alive() && requestId == request;
    }

    private void failed(int request, int status) {
        if (!current(request)) return;
        busy = false;
        activity.status(status);
    }

    private void requestConsent(int request) {
        ConsentInformation info = UserMessagingPlatform.getConsentInformation(activity);
        Runnable after = () -> {
            if (!current(request)) return;
            privacyRequired = info.getPrivacyOptionsRequirementStatus()
                    == ConsentInformation.PrivacyOptionsRequirementStatus.REQUIRED;
            if (info.canRequestAds()) initializeAds(request);
            else failed(request, 2);
        };
        info.requestConsentInfoUpdate(activity, new ConsentRequestParameters.Builder().build(),
                () -> {
                    if (current(request))
                        UserMessagingPlatform.loadAndShowConsentFormIfRequired(activity, error -> after.run());
                }, error -> after.run());
    }

    private void initializeAds(int request) {
        MobileAds.initialize(activity, initialization -> activity.runOnUiThread(() -> loadVideo(request)));
    }

    private void loadVideo(int request) {
        if (!current(request)) return;
        RewardedAd.load(activity, BuildConfig.VIDEO_UNIT, new AdRequest.Builder().build(), new RewardedAdLoadCallback() {
            @Override public void onAdFailedToLoad(LoadAdError error) { failed(request, 2); }
            @Override public void onAdLoaded(RewardedAd ad) {
                if (!current(request)) return;
                if (!activity.hasWindowFocus()) { failed(request, 3); return; }
                final boolean[] earned = {false};
                ad.setFullScreenContentCallback(new FullScreenContentCallback() {
                    @Override public void onAdFailedToShowFullScreenContent(AdError error) { failed(request, 2); }
                    @Override public void onAdDismissedFullScreenContent() {
                        if (!current(request)) return;
                        busy = false;
                        if (!earned[0]) activity.status(3);
                    }
                });
                ad.show(activity, ignored -> {
                    earned[0] = true;
                    activity.videoEarned();
                });
            }
        });
    }
}
