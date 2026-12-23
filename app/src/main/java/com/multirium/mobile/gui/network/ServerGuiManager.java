package com.multirium.mobile.gui.network;

import android.util.Log;
import android.widget.FrameLayout;
import com.multirium.mobile.core.Samp;
import org.json.JSONObject;
import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;

/** Server GUI protocol, independent of the local loading-screen GUIManager. UI thread only. */
public final class ServerGuiManager {
    public static final int NOTIFICATION = 13, SPAWN_SELECTION = 50, WORLD_STATUS = 51, OIL_GAME = 52, OIL_EARNINGS = 53, VEHICLE_RADIAL = 54, INVENTORY = 55, DONATE = 56, CURRENT_TASK = 57, PHONE = 58, DEALER = 59, TUNING = 60, TUNE_PHYSICS = 61, STYLING = 62, STYLE_VISUAL = 63, WHEELS = 64, WHEEL_VISUAL = 65, CLOTHES_SHOP = 66, CONVENIENCE_SHOP = 67, AUTOHUB = 68, FUEL = 69, NPC_DIALOG = 70, FURNITURE = 71, PLAYER_INTERACTION = 72, INJURY = 74, PLAYER_STATE = 200, MAX_JSON = 2048;
    private static final Charset CP1251 = Charset.forName("windows-1251");
    private final Samp activity;
    private final HashMap<Integer, Screen> screens = new HashMap<>();
    public interface Screen {
        void show(JSONObject data);
        void update(JSONObject data);
        void close(JSONObject data);
        void reset();
    }
    public ServerGuiManager(Samp activity, FrameLayout root) {
        this.activity = activity;
        register(NOTIFICATION, new NotificationGui(activity, root, this));
        register(SPAWN_SELECTION, new SpawnSelectionGui(activity, root, this));
        register(NPC_DIALOG, new NpcDialogGui(activity, root, this));
        register(FURNITURE, new FurnitureGui(activity, root, this));
        register(PLAYER_INTERACTION,new PlayerInteractionGui(activity,root,this));
        register(INJURY,new InjuryGui(activity,root,this));
        register(WORLD_STATUS, new WorldStatusGui(activity));
        register(PLAYER_STATE, new Screen() {
            public void show(JSONObject data) { update(data); }
            public void update(JSONObject data) {
                if (activity.mHudManager == null) return;
                if ("auth.success".equals(data.optString("event"))) activity.mHudManager.resetLevel();
                if ("player.progress".equals(data.optString("event")))
                    activity.mHudManager.updateLevel(data.optInt("level", -1), data.optInt("xp", -1), data.optInt("maxXp", -1));
            }
            public void close(JSONObject data) { reset(); }
            public void reset() { if (activity.mHudManager != null) activity.mHudManager.resetLevel(); }
        });
        register(OIL_GAME, new OilGameGui(activity, root, this));
        register(OIL_EARNINGS, new OilEarningsGui(activity));
        register(VEHICLE_RADIAL, new VehicleRadialGui(activity, root, this));
        register(INVENTORY, new InventoryGui(activity, root, this));
        register(DONATE, new DonateGui(activity, root, this));
        register(PHONE, new PhoneGui(activity, root, this));
        register(DEALER, new DealerGui(activity, root, this));
        register(AUTOHUB,new TransportGui(activity,root,this,false));
        register(FUEL,new TransportGui(activity,root,this,true));
        register(CONVENIENCE_SHOP, new ConvenienceShopGui(activity, root, this));
        register(CLOTHES_SHOP, new ClothesShopGui(activity, root, this));
        register(TUNING, new TuningGui(activity, root, this));
        register(STYLING, new StylingGui(activity, root, this));
        register(WHEELS, new WheelGui(activity, root, this));
        register(TUNE_PHYSICS, new NitroGui(activity, root, this));
        register(CURRENT_TASK, new Screen() {
            public void show(JSONObject data) { update(data); }
            public void update(JSONObject data) { if (activity.mHudManager != null) activity.mHudManager.updateCurrentTask(data.optInt("earned"), data.optInt("target")); }
            public void close(JSONObject data) { if (activity.mHudManager != null) activity.mHudManager.updateCurrentTask(1000, 1000); }
            public void reset() { if (activity.mHudManager != null) activity.mHudManager.resetCurrentTask(); }
        });
    }
    private boolean modalHud;
    void setModalHud(boolean hidden){if(modalHud==hidden)return;modalHud=hidden;((PlayerInteractionGui)screens.get(PLAYER_INTERACTION)).block(hidden);((NitroGui)screens.get(TUNE_PHYSICS)).setModal(hidden);if(activity.mHudManager!=null)activity.mHudManager.setModalHudHidden(hidden);if(activity.mChat!=null&&activity.mChat.viewGroup!=null)activity.mChat.viewGroup.setAlpha(hidden?0f:1f);}
    public void notifyLocal(String text,int type){if(text==null||text.isEmpty())return;try{JSONObject j=new JSONObject();j.put("t",type);j.put("d",4);j.put("i",text);screens.get(NOTIFICATION).show(j);}catch(Exception ignored){}}
    public boolean backNpc(){return ((InjuryGui)screens.get(INJURY)).back() || ((PlayerInteractionGui)screens.get(PLAYER_INTERACTION)).back() || ((FurnitureGui)screens.get(FURNITURE)).back() || ((NpcDialogGui)screens.get(NPC_DIALOG)).back();}
    public boolean backStyling(){return ((WheelGui)screens.get(WHEELS)).back() || ((StylingGui)screens.get(STYLING)).back();}
    public boolean backTuning(){return ((TuningGui)screens.get(TUNING)).back();}
    public boolean backDealer(){return ((TransportGui)screens.get(AUTOHUB)).back() || ((TransportGui)screens.get(FUEL)).back() || ((ConvenienceShopGui)screens.get(CONVENIENCE_SHOP)).back() || ((ClothesShopGui)screens.get(CLOTHES_SHOP)).back() || ((DealerGui)screens.get(DEALER)).back();}
    public void requestPhone(){((PhoneGui)screens.get(PHONE)).request();}
    public boolean handlePhoneKey(android.view.KeyEvent event){return ((PhoneGui)screens.get(PHONE)).handleKey(event);}
    public boolean backPhone(){return ((PhoneGui)screens.get(PHONE)).back();}
    public void requestDonate(){((DonateGui)screens.get(DONATE)).request();}
    public boolean backDonate(){return ((DonateGui)screens.get(DONATE)).back();}
    public void requestInventory(){((InventoryGui)screens.get(INVENTORY)).request();}
    public boolean backInventory(){return ((InventoryGui)screens.get(INVENTORY)).back();}
    public void requestVehicleRadial(){((VehicleRadialGui)screens.get(VEHICLE_RADIAL)).request();}
    public boolean backVehicleRadial(){return ((VehicleRadialGui)screens.get(VEHICLE_RADIAL)).back();}
    public void closeVehicleRadial(){((VehicleRadialGui)screens.get(VEHICLE_RADIAL)).onClosed();}
    public void register(int id, Screen screen) {
        if (id < 0 || id > 255 || screen == null || screens.containsKey(id))
            throw new IllegalArgumentException("Invalid or duplicate GUI id: " + id);
        screens.put(id, screen);
    }
    public void receive(int id, byte[] data) {
        if (id < 0 || id > 255 || data == null || data.length < 2 || data.length > MAX_JSON) return;
        try {
            String text;
            try { text = StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(data)).toString(); }
            catch (CharacterCodingException ignored) { text = new String(data, CP1251); }
            JSONObject json = new JSONObject(text);
            if(id==75){com.multirium.mobile.gui.main_menu.MenuMap.receiveLegend(json);return;}
            if(id==INJURY){Screen injury=screens.get(id);if(json.optInt("o")==1){activity.closeQuickMenu();if(activity.mChat!=null)activity.mChat.resetBinder();injury.show(json);}else if(json.optInt("c")==1)injury.close(json);else injury.update(json);return;}
            if(id==73){((PlayerInteractionGui)screens.get(PLAYER_INTERACTION)).project(json);return;}
            if(id==PLAYER_INTERACTION){Screen ix=screens.get(id);if(json.optInt("o")==1){activity.closeQuickMenu();ix.show(json);}else if(json.optInt("c")==1)ix.close(json);else ix.update(json);return;}
            if(id==STYLE_VISUAL||id==WHEEL_VISUAL)return; // handled on native game thread
            if(id==WORLD_STATUS) { ((InjuryGui)screens.get(INJURY)).advertise(); ((NpcDialogGui)screens.get(NPC_DIALOG)).advertise(); ((FurnitureGui)screens.get(FURNITURE)).advertise(); ((PlayerInteractionGui)screens.get(PLAYER_INTERACTION)).advertise(); }
            Screen screen = screens.get(id);
            if (screen == null) { Log.d("MultiriumGUI", "Unregistered GUI " + id); return; }
            if (json.optInt("o") == 1) {if(id!=FURNITURE&&id!=WORLD_STATUS&&id!=NOTIFICATION&&id!=CURRENT_TASK&&id!=OIL_EARNINGS&&id!=TUNE_PHYSICS)((FurnitureGui)screens.get(FURNITURE)).back();if(id==FURNITURE)((NpcDialogGui)screens.get(NPC_DIALOG)).back();if(id!=NOTIFICATION&&id!=WORLD_STATUS&&id!=CURRENT_TASK&&id!=TUNE_PHYSICS)activity.closeQuickMenu();if(id==SPAWN_SELECTION){screens.get(AUTOHUB).reset();screens.get(FUEL).reset();((ConvenienceShopGui)screens.get(CONVENIENCE_SHOP)).reset();((ClothesShopGui)screens.get(CLOTHES_SHOP)).reset();((DealerGui)screens.get(DEALER)).reset();((TuningGui)screens.get(TUNING)).reset();((StylingGui)screens.get(STYLING)).reset();((WheelGui)screens.get(WHEELS)).reset();((NitroGui)screens.get(TUNE_PHYSICS)).reset();}if(id==AUTOHUB||id==FUEL){screens.get(id==AUTOHUB?FUEL:AUTOHUB).reset();}
                if(id==AUTOHUB||id==FUEL||id==TUNING||id==STYLING||id==WHEELS||id==CLOTHES_SHOP||id==CONVENIENCE_SHOP){((PhoneGui)screens.get(PHONE)).hide();((DonateGui)screens.get(DONATE)).closeRequested();((InventoryGui)screens.get(INVENTORY)).closeRequested();closeVehicleRadial();}if(id==PHONE){((DonateGui)screens.get(DONATE)).closeRequested();((InventoryGui)screens.get(INVENTORY)).closeRequested();closeVehicleRadial();}else if(id==SPAWN_SELECTION||id==OIL_GAME||id==INVENTORY||id==DONATE||id==VEHICLE_RADIAL||id==DEALER)((PhoneGui)screens.get(PHONE)).hide();if(id==SPAWN_SELECTION||id==OIL_GAME||id==INVENTORY||id==VEHICLE_RADIAL)((DonateGui)screens.get(DONATE)).closeRequested();if(id==DONATE){closeVehicleRadial();((InventoryGui)screens.get(INVENTORY)).closeRequested();}if(id==SPAWN_SELECTION||id==OIL_GAME||id==INVENTORY) closeVehicleRadial();if(id==SPAWN_SELECTION||id==OIL_GAME||id==VEHICLE_RADIAL)((InventoryGui)screens.get(INVENTORY)).closeRequested();screen.show(json);}
            else if (json.optInt("c") == 1) screen.close(json);
            else screen.update(json);
        } catch (Exception e) { Log.w("MultiriumGUI", "Invalid GUI data for " + id, e); }
    }
    public void send(int id, JSONObject data) {
        if (id < 0 || id > 255 || data == null) return;
        byte[] bytes = data.toString().getBytes(CP1251);
        if (bytes.length > MAX_JSON) return;
        activity.sendServerGuiPacket(id, bytes);
    }
    public void reset() { com.multirium.mobile.gui.hud.HudLegendStore.reset(); for (Screen screen : screens.values()) screen.reset();setModalHud(false); }
}
