package com.multirium.mobile.launcher;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.TextView;
import com.multirium.mobile.R;

/** Shared launcher screen backed by the existing slot and connection controllers. */
public final class LrLauncherPanel extends FrameLayout {
    public static final String EXTRA_CONFIRMED="multirium.lr.character_confirmed";
    public interface Host {
        int selected(); String nick(int slot); boolean empty(int slot); String serverName();
        void select(int slot); void clear(int slot); void logout(); void proceed(); void server(); void social(String name); void click(View v);
    }
    private final Host host;
    private final View home,slots,account;
    private final LrMediaBackground media;
    private boolean accountVisible=false, slotsVisible=false, playbackAllowed=true, busy=false;
    private static final int[] CARDS={R.id.lr40_card0,R.id.lr40_card1,R.id.lr40_card2};
    private static final int[] AVATARS={R.id.lr40_avatar0,R.id.lr40_avatar1,R.id.lr40_avatar2};
    private static final int[] NUM_BG={R.id.lr40_num_bg0,R.id.lr40_num_bg1,R.id.lr40_num_bg2};
    private static final int[] NUM={R.id.lr40_num0,R.id.lr40_num1,R.id.lr40_num2};
    private static final int[] NAME={R.id.lr40_name0,R.id.lr40_name1,R.id.lr40_name2};
    private static final int[] LEVEL={R.id.lr40_level0,R.id.lr40_level1,R.id.lr40_level2};
    public LrLauncherPanel(Activity a,Host host) {
        super(a);this.host=host; setClickable(true);setBackgroundColor(0xff111111);
        home=a.getLayoutInflater().inflate(R.layout.lr40_launcher_main,this,false);
        slots=a.getLayoutInflater().inflate(R.layout.lr40_launcher_slots,this,false);
        account=a.getLayoutInflater().inflate(R.layout.lr41_launcher_account,this,false);
        ((LrScaledLayout)home).setEdgeAnchored(true);
        ((LrScaledLayout)account).setEdgeAnchored(true);
        media=new LrMediaBackground(a,R.drawable.lr40_lr_main_poster,R.raw.launcher_main_screen_video,R.raw.liverussia_music_launcher);
        ((FrameLayout)home).addView(media,0,new LayoutParams(-1,-1));
        addView(home,new LayoutParams(-1,-1));addView(slots,new LayoutParams(-1,-1));addView(account,new LayoutParams(-1,-1));
        wire(home,new int[]{R.id.lr40_play_bg,R.id.lr40_play_circle,R.id.lr40_play_icon,R.id.lr40_play_label},this::showSlots);
        wire(home,new int[]{R.id.lr40_user_bg,R.id.lr40_user_icon,R.id.lr40_user_name},this::showAccount);
        wire(account,new int[]{R.id.lr41_account_back,R.id.lr41_account_title},this::showHome);
        wire(account,new int[]{R.id.lr41_account_logout,R.id.lr41_logout_icon,R.id.lr41_logout_label},this::confirmLogout);
        wire(account,new int[]{R.id.lr41_account_delete,R.id.lr41_delete_icon,R.id.lr41_delete_label},this::confirmDelete);
        wire(home,new int[]{R.id.lr40_server_panel,R.id.lr40_server_caption,R.id.lr40_server_name,R.id.lr40_server_change},host::server);
        wire(home,new int[]{R.id.lr40_social_tg},()->host.social("tg"));wire(home,new int[]{R.id.lr40_social_vk},()->host.social("vk"));
        wire(home,new int[]{R.id.lr40_social_yt},()->host.social("yt"));wire(home,new int[]{R.id.lr40_social_ds},()->host.social("ds"));
        wire(slots,new int[]{R.id.lr40_slots_back},this::showHome);
        wire(slots,new int[]{R.id.lr40_continue_char,R.id.lr40_continue_char_bg},host::proceed);
        for(int i=0;i<3;i++) {final int slot=i+1;
            int[] ids={CARDS[i],AVATARS[i],NUM_BG[i],NUM[i],NAME[i],LEVEL[i]};
            wire(slots,ids,()->{host.select(slot);refresh();});
            for(int id:ids) slots.findViewById(id).setOnLongClickListener(v->{if(!busy&&!host.empty(slot)){host.click(v);host.clear(slot);return true;}return false;});
        }
        showHome();
    }
    private void wire(View parent,int[] ids,Runnable r){for(int id:ids)parent.findViewById(id).setOnClickListener(v->{if(busy)return;host.click(v);r.run();});}
    public void setBusy(boolean value){busy=value;refresh();}
    public void setPlaybackAllowed(boolean yes){playbackAllowed=yes;media.setPlaybackAllowed(yes&&!slotsVisible&&!busy);}
    public void showHome(){accountVisible=false;account.setVisibility(GONE);slotsVisible=false;slots.setVisibility(GONE);home.setVisibility(VISIBLE);setPlaybackAllowed(playbackAllowed);refresh();}
    public void showSlots(){accountVisible=false;account.setVisibility(GONE);slotsVisible=true;home.setVisibility(GONE);slots.setVisibility(VISIBLE);setPlaybackAllowed(playbackAllowed);refresh();}
    public void showAccount(){
        accountVisible=true;slotsVisible=false;slots.setVisibility(GONE);home.setVisibility(VISIBLE);
        account.setVisibility(VISIBLE);account.bringToFront();refresh();setPlaybackAllowed(playbackAllowed);
    }
    private void confirmLogout(){
        if(host.empty(host.selected()))return;
        new AlertDialog.Builder(getContext()).setTitle("Выйти из аккаунта?")
            .setMessage("Выбранный локальный слот будет очищен. Персонаж на сервере сохранится.")
            .setNegativeButton("Отмена",null).setPositiveButton("Выйти",(d,w)->{host.logout();showHome();}).show();
    }
    private void confirmDelete(){
        if(host.empty(host.selected()))return;
        new AlertDialog.Builder(getContext()).setTitle("Удалить аккаунт")
            .setMessage("Удаление серверного аккаунта пока не подключено. Можно только очистить локальный слот; персонаж на сервере сохранится.")
            .setNegativeButton("Отмена",null).setPositiveButton("Очистить слот",(d,w)->{int slot=host.selected();showHome();host.clear(slot);}).show();
    }
    public boolean back(){if(busy)return true;if(accountVisible){showHome();return true;}if(slotsVisible){showHome();return true;}return false;}
    public void refresh(){
        if(host==null)return;
        ((TextView)home.findViewById(R.id.lr40_user_name)).setText(host.empty(host.selected())?"ПРОФИЛЬ":host.nick(host.selected()));
        ((TextView)home.findViewById(R.id.lr40_server_name)).setText(host.serverName());
        boolean signedIn=!host.empty(host.selected());
        ((TextView)account.findViewById(R.id.lr41_account_nick)).setText(signedIn?host.nick(host.selected()):"Нет выбранного персонажа");
        for(int id:new int[]{R.id.lr41_account_logout,R.id.lr41_logout_icon,R.id.lr41_logout_label,R.id.lr41_account_delete,R.id.lr41_delete_icon,R.id.lr41_delete_label}){
            View v=account.findViewById(id);v.setEnabled(signedIn);v.setAlpha(signedIn?1f:.45f);
        }
        for(int i=0;i<3;i++){
            int slot=i+1;boolean selected=slot==host.selected(),empty=host.empty(slot);
            ((ImageView)slots.findViewById(CARDS[i])).setImageResource(selected?R.drawable.lr40_launcher_select_char_item_bg_active:R.drawable.lr40_launcher_select_char_item_bg_unactive);
            ((ImageView)slots.findViewById(NUM_BG[i])).setImageResource(selected?R.drawable.lr40_launcher_select_char_num_bg_active:R.drawable.lr40_launcher_select_char_num_bg_inactive);
            ((TextView)slots.findViewById(NUM[i])).setText(empty?"+":String.valueOf(slot));
            ((TextView)slots.findViewById(NAME[i])).setText(empty?"Создать персонажа":host.nick(slot));
            ((TextView)slots.findViewById(LEVEL[i])).setText(empty?"Свободный слот":"Слот "+slot);
        }
        TextView c=slots.findViewById(R.id.lr40_continue_char);c.setText(busy?"ЗАГРУЗКА…":"ПРОДОЛЖИТЬ");c.setAlpha(busy?.65f:1f);
    }
}
