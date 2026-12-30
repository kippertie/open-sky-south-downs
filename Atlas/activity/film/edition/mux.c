/* Packet copy only. splice.py checks AVC parameters, timestamps, IDR boundaries
   and sample contents before and after running this helper. */
#include <libavformat/avformat.h>
#include <libavcodec/packet.h>
#include <libavutil/error.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
static void fail(const char *message) {
    fprintf(stderr, "splice: %s\n",message);
    exit(2);
}
static void ok(int result) {
    if(result<0) fail(av_err2str(result));
}
static AVFormatContext *open_source(const char *path, int meta) {
    AVFormatContext *f=NULL;
    ok(avformat_open_input(&f,path,meta?av_find_input_format("ffmetadata"):NULL,NULL));
    if(!meta) ok(avformat_find_stream_info(f,NULL));
    return f;
}
static int next_video(AVFormatContext *f,AVPacket *p) {
    for (;;) {
        int r=av_read_frame(f,p);
        if (r==AVERROR_EOF) return 0;
        ok(r);
        if(p->stream_index==0) return 1;
        av_packet_unref(p);
    }
}
int main(int argc,char **argv) {
    if(argc!=6) fail("Usage: mux original inserts metadata mask output");
    av_log_set_level(AV_LOG_ERROR);
    AVFormatContext *base=open_source(argv[1],0),*in=open_source(argv[2],0);
    AVFormatContext *meta=open_source(argv[3],1),*out=NULL;
    AVCodecParameters *v=base->streams[0]->codecpar,*r=in->streams[0]->codecpar;
    if(v->codec_id!=AV_CODEC_ID_H264 || r->codec_id!=v->codec_id ||
       v->width!=r->width || v->height!=r->height ||
       v->extradata_size<=0 || v->extradata_size!=r->extradata_size ||
       memcmp(v->extradata,r->extradata,v->extradata_size)!=0 ||
       av_cmp_q(base->streams[0]->time_base,in->streams[0]->time_base))
        fail("Incompatible video or SPS/PPS");
    size_t total=0;
    char *flags=NULL;
    for(size_t i=0;i<base->nb_chapters;i++){
        AVChapter *c=base->chapters[i];
        int64_t start=av_rescale_q(c->start,c->time_base,(AVRational){1,50});
        int64_t end=av_rescale_q(c->end,c->time_base,(AVRational){1,50});
        if(start!=(int64_t)total || end<=start || end>10000000 || i>=strlen(argv[4]))
            fail("Unexpected chapter mask or chapter times");
        flags=av_realloc(flags,end);
        if(!flags)fail("Unable to allocate edit map");
        memset(flags+start,argv[4][i],end-start);
        total=end;
    }
    if(strlen(argv[4])!=base->nb_chapters || meta->nb_chapters!=base->nb_chapters)
        fail("Chapter count does not match");
    ok(avformat_alloc_output_context2(&out,NULL,"mp4",argv[5]));
    for(unsigned i=0;i<base->nb_streams;i++){
        AVStream *src=base->streams[i];
        if(src->codecpar->codec_type==AVMEDIA_TYPE_DATA) continue;
        AVStream *dst=avformat_new_stream(out,NULL);
        if(!dst || (unsigned)dst->index!=i || i>1) fail("Unexpected stream layout");
        ok(avcodec_parameters_copy(dst->codecpar,src->codecpar));
        dst->time_base=src->time_base;
        dst->avg_frame_rate=src->avg_frame_rate;
        dst->sample_aspect_ratio=src->sample_aspect_ratio;
        dst->disposition=src->disposition;
        ok(av_dict_copy(&dst->metadata,src->metadata,0));
    }
    ok(av_dict_copy(&out->metadata,meta->metadata,0));
    out->nb_chapters=meta->nb_chapters;out->chapters=meta->chapters;
    meta->nb_chapters=0;meta->chapters=NULL;
    AVDictionary *opt=NULL;
    ok(av_dict_set(&opt,"movflags","+faststart",0));
    ok(avio_open(&out->pb,argv[5],AVIO_FLAG_WRITE));
    ok(avformat_write_header(out,&opt)); av_dict_free(&opt);
    AVPacket *p=av_packet_alloc();
    if(!p)fail("No packet memory");
    size_t idx=0;
    for(;;) {
        int err=av_read_frame(base,p);
        if(err==AVERROR_EOF)break;
        ok(err);
        int stream=p->stream_index;
        if(base->streams[stream]->codecpar->codec_type==AVMEDIA_TYPE_DATA){
            av_packet_unref(p);continue;
        }
        if(stream==0){
            if(idx>=total)fail("Excess input frames");
            if(flags[idx]=='1'){
                int64_t time=p->dts;
                av_packet_unref(p);
                if(!next_video(in,p))fail("Missing insert frames");
                p->pts+=time-p->dts;
                p->dts=time;
            }
            idx++;
        }
        p->pos=-1;
        av_packet_rescale_ts(p,base->streams[stream]->time_base,out->streams[stream]->time_base);
        ok(av_interleaved_write_frame(out,p));
    }
    if(idx!=total || next_video(in,p))fail("Unexpected end of picture");
    av_packet_free(&p); av_free(flags);
    ok(av_write_trailer(out));ok(avio_closep(&out->pb));
    avformat_free_context(out);
    avformat_close_input(&meta);avformat_close_input(&in);avformat_close_input(&base);
    return 0;
}
