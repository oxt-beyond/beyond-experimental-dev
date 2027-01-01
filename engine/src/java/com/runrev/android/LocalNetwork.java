/* Copyright (C) 2026 OXT-Beyond contributors.

This file is part of OXT-Beyond.

OXT-Beyond is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License v3 as published by the Free
Software Foundation.

OXT-Beyond is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with OXT-Beyond.  If not see <http://www.gnu.org/licenses/>.  */

package com.runrev.android;

import android.app.Activity;
import android.content.Context;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.text.TextUtils;
import android.util.Log;
import android.webkit.WebView;

import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

// OXT-Beyond: Android 17 and newer keep an app that targets API 37 from the other
// devices on the local network (a printer, a board, another phone) until its user
// lets it: what the app sends there goes nowhere, and a connection ends when its
// time is over. An app whose manifest declares the permission (the Android card's
// "Local Network") asks the user the first time in each run that it loads a URL, or
// shows a page or a video, of the local network, and goes on when the user has
// answered. An app that does not declare it, one that targets less, and any app on
// older Android, is never asked and goes on at once, as before
public class LocalNetwork
{
    public static final String ACCESS_LOCAL_NETWORK = "android.permission.ACCESS_LOCAL_NETWORK";
    
    // Android asks one question at a time, and answers one that comes while another
    // is out with nothing, at once: ours is asked again then, for as long as two minutes
    protected static final int ASK_AGAIN_AFTER = 500;
    protected static final int ASK_TIMES = 240;
    
    // The question, once it is asked in this run, and whether it is answered
    protected static Question s_question;
    protected static boolean s_answered;
    
    protected static class Question implements Runnable
    {
        protected final Activity m_activity;
        protected int m_times;
        
        public Question(Activity p_activity)
        {
            m_activity = p_activity;
        }
        
        @Override
        public void run()
        {
            synchronized (LocalNetwork.class)
            {
                if (s_answered)
                    return;
            }
            m_times++;
            m_activity.requestPermissions(new String[] {ACCESS_LOCAL_NETWORK}, Engine.LOCAL_NETWORK_REQUEST_CODE);
        }
    }
    
    // Whether Android keeps the app from the local network
    protected static boolean isKeptOut(Context p_context)
    {
        return p_context.getApplicationInfo().targetSdkVersion >= 37 &&
            p_context.checkSelfPermission(ACCESS_LOCAL_NETWORK) != PackageManager.PERMISSION_GRANTED;
    }
    
    // Whether it does, and the app may ask its user, who has not answered yet
    protected static boolean mustAsk(Context p_context)
    {
        synchronized (LocalNetwork.class)
        {
            if (s_answered)
                return false;
        }
        return p_context instanceof Activity && isKeptOut(p_context) &&
            Utils.declaresPermission(p_context, ACCESS_LOCAL_NETWORK);
    }
    
    // The app, for a connection that the engine makes. Null once the engine has
    // finished: a connection of it can still be on its way then
    protected static Context getApp()
    {
        Engine t_engine = Engine.getEngine();
        return t_engine == null ? null : t_engine.getContext();
    }
    
    // Before the engine connects to the host: returns at once, or when the user has
    // answered. Not for the thread that shows the question (Android's), nor for the
    // engine's
    public static void askFor(String p_host)
    {
        askFor(getApp(), p_host);
    }
    
    protected static void askFor(Context p_context, String p_host)
    {
        if (Build.VERSION.SDK_INT < 37 || !mustAsk(p_context) || !LocalAddress.isLocalHost(p_host))
            return;
        synchronized (LocalNetwork.class)
        {
            if (s_question == null)
            {
                s_question = new Question((Activity)p_context);
                new Handler(Looper.getMainLooper()).post(s_question);
            }
            try
            {
                while (!s_answered)
                    LocalNetwork.class.wait();
            }
            catch (InterruptedException e)
            {
                Thread.currentThread().interrupt();
            }
        }
    }
    
    // Android's answer (Engine.onRequestPermissionsResult)
    public static void onAnswer(int[] p_results)
    {
        synchronized (LocalNetwork.class)
        {
            if (s_question != null && p_results.length == 0 && s_question.m_times < ASK_TIMES)
            {
                new Handler(Looper.getMainLooper()).postDelayed(s_question, ASK_AGAIN_AFTER);
                return;
            }
            s_answered = true;
            LocalNetwork.class.notifyAll();
        }
    }
    
    // After a connection that was not made in time: says in Android's log why, when
    // that is the reason, as neither Android nor the connection does
    public static void explain(String p_host)
    {
        Context t_app = getApp();
        if (Build.VERSION.SDK_INT < 37 || t_app == null || !isKeptOut(t_app) || !LocalAddress.isLocalHost(p_host))
            return;
        Log.w("revandroid.LocalNetwork", "Android keeps this app from " + p_host + ", on the local network: " +
              (Utils.declaresPermission(t_app, ACCESS_LOCAL_NETWORK) ? "its user has not allowed it" :
               "its manifest does not declare " + ACCESS_LOCAL_NETWORK +
               " (Local network among the Permissions of the Android standalone settings)"));
    }
    
    // The pages and videos that wait for the answer, in their order
    protected static ExecutorService s_views;
    protected static int s_waiting_views;
    
    // Has a view show what is at the URL (p_show): at once, or when the user has
    // answered. On Android's thread, which p_show is for too
    public static void show(final Context p_context, String p_url, final Runnable p_show)
    {
        final String t_host = p_url == null ? null : Uri.parse(p_url).getHost();
        if (s_waiting_views == 0 && (Build.VERSION.SDK_INT < 37 || TextUtils.isEmpty(t_host) || !mustAsk(p_context)))
        {
            p_show.run();
            return;
        }
        if (s_views == null)
            s_views = Executors.newSingleThreadExecutor();
        s_waiting_views++;
        s_views.execute(new Runnable()
        {
            @Override
            public void run()
            {
                askFor(p_context, t_host);
                new Handler(Looper.getMainLooper()).post(new Runnable()
                {
                    @Override
                    public void run()
                    {
                        s_waiting_views--;
                        p_show.run();
                    }
                });
            }
        });
    }
    
    // The same for a browser's page
    public static void loadPage(final WebView p_view, final String p_url)
    {
        show(p_view.getContext(), p_url, new Runnable()
        {
            @Override
            public void run()
            {
                p_view.loadUrl(p_url);
            }
        });
    }
}
