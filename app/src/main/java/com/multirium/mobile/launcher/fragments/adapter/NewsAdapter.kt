package com.multirium.mobile.launcher.fragments.adapter

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Handler
import android.view.LayoutInflater
import android.view.View
import android.view.ViewGroup
import android.view.animation.AnimationUtils
import android.widget.ImageView
import androidx.constraintlayout.widget.ConstraintLayout
import androidx.recyclerview.widget.RecyclerView
import com.bumptech.glide.Glide
import com.multirium.mobile.R
import com.multirium.mobile.launcher.fragments.adapter.NewsAdapter.NewsViewHolder
import com.multirium.mobile.launcher.web.NewsInfoResponse

class NewsAdapter(var context: Context, var nlist: ArrayList<NewsInfoResponse>) :
    RecyclerView.Adapter<NewsViewHolder?>() {
    override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): NewsViewHolder {
        val v =
            LayoutInflater.from(context).inflate(R.layout.launcher_home_news_item, parent, false)
        return NewsViewHolder(v)
    }

    override fun onBindViewHolder(holder: NewsViewHolder, position: Int) {
        val news = nlist[position]
        //holder.title.setText(news.title);
        val imageUrl = news.imageUrl
        if (imageUrl != null && !imageUrl.isEmpty()) {
            Glide.with(context).load(imageUrl).into(holder.image)
        } else {
            Glide.with(context).load(R.drawable.launcher_home_video_example).into(holder.image)
        }
        holder.container.setOnClickListener { view ->
            view.startAnimation(
                AnimationUtils.loadAnimation(
                    context,
                    R.anim.button_click
                )
            )
            Handler().postDelayed({
                holder.hcontext.startActivity(
                    Intent("android.intent.action.VIEW", Uri.parse(news.url))
                )
            }, 200)
        }
    }

    override fun getItemCount(): Int {
        return nlist.size
    }

    inner class NewsViewHolder(itemView: View) : RecyclerView.ViewHolder(itemView) {
        //public TextView title;

        //title = itemView.findViewById(R.id.title);
        var image: ImageView =
            itemView.findViewById(R.id.preview_image)
        var container: ConstraintLayout = itemView.findViewById(R.id.video_item)
        var hcontext: Context = context
    }

    private fun setAnimation(view: View) {
        val anim = AnimationUtils.loadAnimation(context, R.anim.button_click)
        view.startAnimation(anim)
    }
}