/* GStreamer
 * Copyright (C) <1999> Erik Walthinsen <omega@cse.ogi.edu>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */


#ifndef __GST_QTDEMUX_H__
#define __GST_QTDEMUX_H__

#include <gst/gst.h>
#include <gst/base/gstadapter.h>
#include <gst/base/gstflowcombiner.h>
#include "gstisoff.h"

G_BEGIN_DECLS

GST_DEBUG_CATEGORY_EXTERN (qtdemux_debug);
#define GST_CAT_DEFAULT qtdemux_debug

#define GST_TYPE_QTDEMUX \
  (gst_qtdemux_get_type())
#define GST_QTDEMUX(obj) \
  (G_TYPE_CHECK_INSTANCE_CAST((obj),GST_TYPE_QTDEMUX,GstQTDemux))
#define GST_QTDEMUX_CLASS(klass) \
  (G_TYPE_CHECK_CLASS_CAST((klass),GST_TYPE_QTDEMUX,GstQTDemuxClass))
#define GST_IS_QTDEMUX(obj) \
  (G_TYPE_CHECK_INSTANCE_TYPE((obj),GST_TYPE_QTDEMUX))
#define GST_IS_QTDEMUX_CLASS(klass) \
  (G_TYPE_CHECK_CLASS_TYPE((klass),GST_TYPE_QTDEMUX))

#define GST_QTDEMUX_CAST(obj) ((GstQTDemux *)(obj))

/* qtdemux produces these for atoms it cannot parse */
#define GST_QT_DEMUX_PRIVATE_TAG "private-qt-tag"
#define GST_QT_DEMUX_CLASSIFICATION_TAG "classification"

#define GST_QTDEMUX_MAX_STREAMS         32

typedef struct _GstQTDemux GstQTDemux;
typedef struct _GstQTDemuxClass GstQTDemuxClass;
typedef struct _QtDemuxStream QtDemuxStream;

typedef struct _HeifImage HeifImage;
typedef struct _Reference Reference;
typedef struct _PropertyAssociation PropertyAssociation;
typedef struct _PropertyAssociationEntry PropertyAssociationEntry;
typedef struct _Property Property;
typedef struct _HvcCProperty HvcCProperty;
typedef struct _IspeProperty IspeProperty;
typedef enum   _PROPERTY_ID PROPERTY_ID;
typedef gint   heif_item_id;



enum _PROPERTY_ID {
  PROPERTY_ID_HVCC,
  PROPERTY_ID_ISPE,
};

struct _Property {
  PROPERTY_ID property_id;
  gpointer pproperty;
};

struct _HvcCProperty {
  GstBuffer *buf;
  guint codec_data_size;
};

struct _IspeProperty {
  guint32 image_width;
  guint32 image_height;
};

struct _PropertyAssociationEntry {
  heif_item_id item_ID;
  GPtrArray *associations;  //PropertyAssociation
};

struct _PropertyAssociation {
  gboolean essential;
  gint property_index;
};

enum
{
  PROP_0,
  PROP_HEIF_MODE,
  PROP_SEEK_TO_IMAGE,
};

enum {
  HEIF_MODE_PRIMARY_IMAGE_ONLY,
  HEIF_MODE_MASTER_IMAGE_ONLY,
  HEIF_MODE_THUMBNAIL_IMAGE_ONLY,
  HEIF_MODE_MAX,
};

struct _Reference {
  heif_item_id from_item_id;
  GArray *to_item_id;
};

struct _HeifImage {
  heif_item_id id;
  gboolean  is_primary;
  gboolean  is_thumbnail;
  guint8  method;
  GArray *extent_list;
};

typedef struct _Extent
{
  guint64 index;
  guint64 offset;
  guint64 length;
} Extent;

struct _GstQTDemux {
  GstElement element;

  /* pads */
  GstPad *sinkpad;

  QtDemuxStream *streams[GST_QTDEMUX_MAX_STREAMS];
  gint     n_streams;
  gint     n_video_streams;
  gint     n_audio_streams;
  gint     n_sub_streams;

  GstFlowCombiner *flowcombiner;

  gboolean have_group_id;
  guint group_id;

  guint  major_brand;
  GstBuffer *comp_brands;
  GNode *moov_node;
  GNode *moov_node_compressed;
  GNode *meta_node;

  guint32 timescale;
  GstClockTime duration;

  gboolean fragmented;
  gboolean fragmented_seek_pending;
  guint64 moof_offset;

  gint state;

  gboolean pullbased;
  gboolean posted_redirect;

  /* push based variables */
  guint neededbytes;
  guint todrop;
  GstAdapter *adapter;
  GstBuffer *mdatbuffer;
  guint64 mdatleft;
  /* When restoring the mdat to the adatpter, this buffer
   * stores any trailing data that was after the last atom parsed as it
   * has to be restored later along with the correct offset. Used in
   * fragmented scenario where mdat/moof are one after the other
   * in any order.
   *
   * Check https://bugzilla.gnome.org/show_bug.cgi?id=710623 */
  GstBuffer *restoredata_buffer;
  guint64 restoredata_offset;

  guint64 offset;
  /* offset of the mdat atom */
  guint64 mdatoffset;
  guint64 first_mdat;
  gboolean got_moov;
  guint64 last_moov_offset;
  guint header_size;

  GstTagList *tag_list;

  /* configured playback region */
  GstSegment segment;
  GstEvent *pending_newsegment;
  guint32 segment_seqnum;
  gboolean upstream_format_is_time; /* qtdemux received upstream
                                     * newsegment in TIME format which likely
                                     * means that upstream is driving the pipeline
                                     * (adaptive demuxers / dlna) */
  guint32 offset_seek_seqnum;
  gint64 seek_offset;
  gint64 push_seek_start;
  gint64 push_seek_stop;

#if 0
  /* gst index support */
  GstIndex *element_index;
  gint index_id;
#endif

  gboolean upstream_seekable;
  gint64 upstream_size;

  /* MSS streams have a single media that is unspecified at the atoms, so
   * upstream provides it at the caps */
  GstCaps *media_caps;
  gboolean exposed;
  gboolean mss_mode; /* flag to indicate that we're working with a smoothstreaming fragment
                      * Mss doesn't have 'moov' or any information about the streams format,
                      * requiring qtdemux to expose and create the streams */
  guint64 fragment_start;
  guint64 fragment_start_offset;

  gint64 chapters_track_id;

  /* protection support */
  GPtrArray *protection_system_ids; /* Holds identifiers of all content protection systems for all tracks */
  GQueue protection_event_queue; /* holds copy of upstream protection events */
  guint64 cenc_aux_info_offset;
  guint8 *cenc_aux_info_sizes;
  guint32 cenc_aux_sample_count;

  /* heif support */
  gboolean image_sequence;
  gboolean is_heif_image;           /* set TRUE when it's image or image collection; heif image sequence, set FALSE; */
  guint32  heif_mode;
  gboolean need_idat;
  guint32  iref_field_size;
  guint32  seek_to_image_index;
  guint32  primary_image_id;        /* primary image item id */
  guint32  primary_image_index;     /* primary image index in master image list */
  GPtrArray *image_list;            /* Image List */
  GPtrArray *master_image_list;     /* master Image List */
  GPtrArray *thumbnail_list;        /* thumbnail List */
  GPtrArray *ref_image_list;        /* Reference List */
  GHashTable *image_table;          /* image table */
  GPtrArray *property_association_entry_list; /* PropertyAssociationEntry */
  GArray *property_list;            /* Property List */
};

struct _GstQTDemuxClass {
  GstElementClass parent_class;
};

GType gst_qtdemux_get_type (void);

G_END_DECLS

#endif /* __GST_QTDEMUX_H__ */
