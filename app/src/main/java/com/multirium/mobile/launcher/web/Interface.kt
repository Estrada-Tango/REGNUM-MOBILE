package com.multirium.mobile.launcher.web

import retrofit2.Call
import retrofit2.http.GET

interface Interface {
    @get:GET("https://37.230.210.196.sslip.io/vlad/servers.json")
    val servers: Call<List<ServerInfoResponse?>?>?

    @get:GET("https://www.dropbox.com/scl/fi/anxlvi22wyrbjmheauwko/news.json?rlkey=i9b68legb069mij0u0off01lu&st=bqp1lyet&dl=1")
    val news: Call<List<NewsInfoResponse?>?>?
}
