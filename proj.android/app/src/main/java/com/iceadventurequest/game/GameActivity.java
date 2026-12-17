package com.iceadventurequest.game;

import android.content.SharedPreferences;
import android.content.pm.ActivityInfo;
import android.app.AlertDialog;
import android.view.Gravity;
import android.widget.TextView;
import android.util.Base64;
import android.view.InputDevice;
import android.view.MotionEvent;
import com.android.billingclient.api.*;
import org.cocos2dx.lib.Cocos2dxActivity;
import org.cocos2dx.lib.Cocos2dxHelper;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.security.KeyFactory;
import java.security.Signature;
import java.security.spec.X509EncodedKeySpec;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.ConcurrentHashMap;

public class GameActivity extends Cocos2dxActivity {
    private static final String[] IDS = {"pay_gems100000","pay_gems40000","pay_gems20000","pay_gems6000",
            "pay_gems2800","pay_gems500","pay_onetime_1","pay_onetime_2"};
    private static volatile GameActivity active;
    private final Map<Integer, ProductDetails> catalog = new ConcurrentHashMap<>();
    private BillingClient billing;
    private boolean storeOpened, connecting;
    private final RewardedVideo video = new RewardedVideo(this);
    private SharedPreferences journal;

    private static native void scrollWheel(float x, float y, float ticks);
    private static native void serviceStatus(int code);
    private static native boolean deliverPurchase(int index, String token, int count);
    private static native boolean deliverVideo(long earnedAt);

    @Override protected void prepareGame() {
        if (!BuildConfig.USE_OBB) {
            startGame();
            return;
        }
        TextView loading = new TextView(this);
        loading.setGravity(Gravity.CENTER);
        loading.setText("Checking game files…");
        setContentView(loading);
        final String name = "main." + BuildConfig.VERSION_CODE + "." + getPackageName() + ".obb";
        new Thread(() -> {
            try (InputStream info = getAssets().open("game-obb.properties")) {
                File folder = getObbDir();
                if (folder == null) throw new IOException("Storage unavailable");
                File expansion = new File(folder, name);
                GameExpansion.verify(expansion, info);
                Cocos2dxHelper.setObbFile(expansion);
                runOnUiThread(() -> {
                    if (!isFinishing() && !isDestroyed()) startGame();
                });
            } catch (IOException | SecurityException failure) {
                android.util.Log.e("IceQuest", "Cannot load " + name, failure);
                runOnUiThread(() -> {
                    if (isFinishing() || isDestroyed()) return;
                    new AlertDialog.Builder(this)
                        .setTitle("Game files missing or damaged")
                        .setMessage("Copy the matching game file to this location, then retry:\n\n" +
                                    "Android/obb/" + getPackageName() + "/" + name)
                        .setPositiveButton("Retry", (dialog, button) -> prepareGame())
                        .setNegativeButton("Exit", (dialog, button) -> finish())
                        .setCancelable(false).show();
                });
            }
        }, "Check game files").start();
    }

    @Override protected void startGame() {
        super.startGame();
        if (getGLSurfaceView() != null) {
            getGLSurfaceView().setOnGenericMotionListener((view, event) -> {
                if (event.getActionMasked() != MotionEvent.ACTION_SCROLL ||
                    !event.isFromSource(InputDevice.SOURCE_CLASS_POINTER) ||
                    view.getWidth() == 0 || view.getHeight() == 0) return false;
                float ticks = event.getAxisValue(MotionEvent.AXIS_VSCROLL);
                if (ticks == 0) return false;
                float x = event.getX() / view.getWidth();
                float y = 1.f - event.getY() / view.getHeight();
                runOnGLThread(() -> scrollWheel(x, y, ticks));
                return true;
            });
        }
        journal = getSharedPreferences("reward-delivery", MODE_PRIVATE);
        active = this;
    }
    boolean alive() { return active == this && !isFinishing() && !isDestroyed(); }
    void status(int code) {
        if (alive()) runOnGLThread(() -> { if (alive()) serviceStatus(code); });
    }
    @Override protected void onResume() {
        super.onResume();
        if (storeOpened) recover();
    }
    @Override protected void onDestroy() {
        if (active == this) active = null;
        if (billing != null) billing.endConnection();
        super.onDestroy();
    }
    // The campaign stays portrait. Only Pet Home follows the device sensor.
    public static void setPetHomeRotation(boolean enabled) {
        GameActivity a = active;
        if (a == null) return;
        a.runOnUiThread(() -> {
            if (!a.alive()) return;
            int orientation = enabled ? ActivityInfo.SCREEN_ORIENTATION_SENSOR
                                      : ActivityInfo.SCREEN_ORIENTATION_PORTRAIT;
            if (a.getRequestedOrientation() != orientation) a.setRequestedOrientation(orientation);
        });
    }

    public static void refreshStore() {
        GameActivity a = active;
        if (a != null) a.runOnUiThread(() -> {
            if (!a.alive()) return;
            a.storeOpened = true;
            a.recover();
        });
    }
    private void recover() {
        long earned = journal.getLong("video", 0);
        if (earned != 0) sendVideo(earned);
        if (BuildConfig.BILLING_KEY.isEmpty()) return;
        if (billing == null) {
            billing = BillingClient.newBuilder(this).setListener((result, orders) -> {
                if (result.getResponseCode() == BillingClient.BillingResponseCode.OK && orders != null) {
                    for (Purchase order : orders) deliver(order);
                } else status(result.getResponseCode() == BillingClient.BillingResponseCode.USER_CANCELED ? 3 : 2);
            }).enablePendingPurchases(PendingPurchasesParams.newBuilder().enableOneTimeProducts().build())
                    .enableAutoServiceReconnection().build();
        }
        if (billing.isReady()) { query(); return; }
        if (connecting) return;
        connecting = true;
        billing.startConnection(new BillingClientStateListener() {
            public void onBillingSetupFinished(BillingResult result) {
                connecting = false;
                if (alive() && result.getResponseCode() == BillingClient.BillingResponseCode.OK) query();
            }
            public void onBillingServiceDisconnected() { connecting = false; catalog.clear(); }
        });
    }
    private void query() {
        List<QueryProductDetailsParams.Product> products = new ArrayList<>();
        for (String id : IDS) products.add(QueryProductDetailsParams.Product.newBuilder().setProductId(id)
                .setProductType(BillingClient.ProductType.INAPP).build());
        billing.queryProductDetailsAsync(QueryProductDetailsParams.newBuilder().setProductList(products).build(),
                (result, response) -> {
                    if (!alive()) return;
                    catalog.clear();
                    if (result.getResponseCode() != BillingClient.BillingResponseCode.OK) return;
                    for (ProductDetails p : response.getProductDetailsList()) {
                        int i = Arrays.asList(IDS).indexOf(p.getProductId());
                        if (i >= 0 && p.getOneTimePurchaseOfferDetails() != null) catalog.put(i, p);
                    }
                });
        billing.queryPurchasesAsync(QueryPurchasesParams.newBuilder().setProductType(BillingClient.ProductType.INAPP).build(),
                (result, orders) -> {
                    if (alive() && result.getResponseCode() == BillingClient.BillingResponseCode.OK)
                        for (Purchase order : orders) deliver(order);
                });
    }
    public static String price(int index) {
        GameActivity a = active;
        ProductDetails p = a == null ? null : a.catalog.get(index);
        return p == null ? "" : p.getOneTimePurchaseOfferDetails().getFormattedPrice();
    }
    public static boolean buy(int index) {
        GameActivity a = active;
        if (a == null || !a.catalog.containsKey(index)) return false;
        a.runOnUiThread(() -> {
            ProductDetails p = a.catalog.get(index);
            if (!a.alive() || p == null || !a.billing.isReady()) { a.status(2); return; }
            BillingFlowParams.ProductDetailsParams.Builder detail =
                    BillingFlowParams.ProductDetailsParams.newBuilder().setProductDetails(p);
            String offer = p.getOneTimePurchaseOfferDetails().getOfferToken();
            if (offer != null && !offer.isEmpty()) detail.setOfferToken(offer);
            BillingResult result = a.billing.launchBillingFlow(a, BillingFlowParams.newBuilder()
                    .setProductDetailsParamsList(Collections.singletonList(detail.build())).build());
            if (result.getResponseCode() != BillingClient.BillingResponseCode.OK) { a.status(2); a.recover(); }
        });
        return true;
    }
    private boolean signed(Purchase order) {
        try {
            Signature verifier = Signature.getInstance("SHA1withRSA");
            verifier.initVerify(KeyFactory.getInstance("RSA").generatePublic(
                    new X509EncodedKeySpec(Base64.decode(BuildConfig.BILLING_KEY, Base64.DEFAULT))));
            verifier.update(order.getOriginalJson().getBytes(StandardCharsets.UTF_8));
            return verifier.verify(Base64.decode(order.getSignature(), Base64.DEFAULT));
        } catch (Exception ex) { return false; }
    }
    private void deliver(Purchase p) {
        if (p.getPurchaseState() == Purchase.PurchaseState.PENDING) { status(5); return; }
        if (p.getPurchaseState() != Purchase.PurchaseState.PURCHASED || !getPackageName().equals(p.getPackageName())
                || p.getProducts().size() != 1 || !signed(p)) { status(2); return; }
        int i = Arrays.asList(IDS).indexOf(p.getProducts().get(0));
        if (i < 0) return;
        // Nonconsumable bundles can be restored on another install even if already acknowledged.
        runOnGLThread(() -> {
            if (!alive()) return;
            boolean saved = deliverPurchase(i, p.getPurchaseToken(), p.getQuantity());
            if (!saved) { serviceStatus(6); return; }
            runOnUiThread(() -> {
                if (!alive() || !billing.isReady()) return;
                if (i < 6) {
                    billing.consumeAsync(ConsumeParams.newBuilder().setPurchaseToken(p.getPurchaseToken()).build(),
                            (result, token) -> status(result.getResponseCode()==BillingClient.BillingResponseCode.OK ? 4 : 2));
                } else if (!p.isAcknowledged()) {
                    billing.acknowledgePurchase(AcknowledgePurchaseParams.newBuilder().setPurchaseToken(p.getPurchaseToken()).build(),
                            result -> status(result.getResponseCode()==BillingClient.BillingResponseCode.OK ? 4 : 2));
                }
            });
        });
    }
    public static boolean videoAvailable() {
        return !BuildConfig.VIDEO_UNIT.isEmpty();
    }
    public static boolean watch() {
        GameActivity a = active;
        if (a == null || !videoAvailable()) return false;
        a.runOnUiThread(() -> {
            if (!a.alive()) return;
            if (a.journal.getLong("video",0) != 0) { a.recover(); return; }
            a.video.show();
        });
        return true;
    }
    public static void leaveVideo() {
        GameActivity a = active;
        if (a != null) a.runOnUiThread(a.video::leave);
    }
    public static boolean privacyRequired() {
        GameActivity a = active;
        return a != null && a.video.privacyRequired();
    }
    public static void privacyOptions() {
        GameActivity a = active;
        if (a != null) a.runOnUiThread(() -> {
            if (a.alive()) a.video.privacyOptions();
        });
    }
    void videoEarned() {
        long now = System.currentTimeMillis()/1000;
        if (journal.edit().putLong("video",now).commit()) sendVideo(now);
        else status(6);
    }
    private void sendVideo(long earnedAt) {
        runOnGLThread(() -> {
            if (!alive()) return;
            if (!deliverVideo(earnedAt)) { serviceStatus(6); return; }
            if (journal.getLong("video",0) == earnedAt) journal.edit().remove("video").commit();
            serviceStatus(4);
        });
    }
}
