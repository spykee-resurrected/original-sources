#!/usr/bin/env python

# $Id: spykee_prod_test_asus.py 1989 2008-06-13 12:19:02Z bagland $ 
#
#  Copyright (c) 2008 by WaveStorm SAS
#  
#  This program is free software; you can redistribute it and/or modify it
#  under the terms of the GNU General Public License as published by the
#  Free Software Foundation; either version 2 of the License, or (at your
#  option) any later version.
# 
# This program is distributed in the hope that it will be useful, but
# WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
# or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
# for more details.
# 
# You should have received a copy of the GNU General Public License
# along with this program; if not, write to the Free Software Foundation,
#  Inc., 675 Mass Ave, Cambridge, MA 02139, USA.

import socket
import sys
import cairo
import datetime
import gtk, gtk.glade, gtk.gdk, gobject
import pango
import math
import threading
import platform, time, os, gc
import wave

if platform.system() == "Linux":
    import ossaudiodev

FPS_UPDATE = 30

#DIRECTORY = "C:/Documents and Settings/bagland/Bureau/"
DIRECTORY = ""


class wdw:
    def __init__(self):
        #Set the Glade file
        self.gladefile = "glade/spykee_prod_test_asus.glade"  
        self.wTree = gtk.glade.XML(self.gladefile)
        self.img_size = (320,240)
        
        
        #connect signal handlers
        self.dic = { "on_main_destroy" : gtk.main_quit ,
               }
        self.wTree.signal_autoconnect(self.dic)
        self.main_window = self.wTree.get_widget("main_window")
        self.robot_ip = self.wTree.get_widget("label_ip")
        self.robot_uid = self.wTree.get_widget("label_uid")
        self.robot_fps = self.wTree.get_widget("label_fps")
        self.log_view = self.wTree.get_widget("log_view")
        self.log_buffer =  self.log_view.get_buffer()
        self.robot_fps.set_label("")
        self.robot_id = None
        self.label_fps = self.wTree.get_widget("label_fps_text")
        
        #if platform.system() == "Linux":
        self.do_fps = True
        self.label_fps.set_property("visible", True)
        self.robot_fps.set_property("visible", True)
        #else:
#            self.label_fps.set_property("visible", False)
 #           self.robot_fps.set_property("visible", False)
  #          self.do_fps = False
        
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, 0)
        self.s.bind(('', 1234))
        gobject.io_add_watch(self.s, gobject.IO_IN, self.cb)
        self.main_window.set_title("Spykee Production Test (" + "$Rev: 1989 $".split()[1]+")")
        
        self.sock_cmd = None
        
        self.discover = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, 0)
        self.discover.bind(('', 1235))
        gobject.io_add_watch(self.discover, gobject.IO_IN, self.discover_cb)
        
        gobject.timeout_add(1000, self.timeout)
        self.img_1s = 0
        self.img_1m = 0
        self.timeout_count = 0
        self.fps_1m = 30.0
        
        self.event_id = None
        
        self.audio_data = ""
        
        if platform.system() == "Linux":
            try:
                self.dsp = ossaudiodev.open('/dev/dsp','w')
                self.dsp.setparameters(ossaudiodev.AFMT_S16_LE, 1, 16000)
            except:
                self.dsp = None
        else:
            self.dsp = None
        
        self.elapsed_time_init()
        
    def elapsed_time_init(self):
        if platform.system() == "Linux":
            self.last_1m_timeout = datetime.datetime.now()
            self.last_timeout = datetime.datetime.now()
        else:  
            self.last_1m_timeout = time.clock()
            self.last_timeout = time.clock()
        
    def elapsed_time(self, ref):
         if platform.system() == "Linux":
             now = datetime.datetime.now()
             delta = now - ref
             return (delta.seconds+delta.microseconds/1000000.0, now)
         else:
             now = time.clock()
             return (now - ref, now) 
                    
    def timeout(self):
        gc.collect()
        
        if self.img_1s == 0:
            self.img_counter = 0
            self.robot_uid.set_label("")
            self.robot_fps.set_label("")
            self.robot_ip.set_label("")
            iter = self.log_buffer.get_start_iter()
            if self.robot_id:
                self.log_buffer.insert(iter, "--------------------\n(" + self.robot_id + ") disconnection\n")
            if len(self.audio_data):
                fd = wave.open(DIRECTORY + "audio-%s.wav" % self.robot_id, "wb")
                fd.setparams((1, 2, 16000, 0, "NONE", None))
                fd.writeframes(self.audio_data)
                fd.close()
                self.audio_data = ""
            self.robot_id = None
            if self.sock_cmd:
                if self.event_id:
                    gobject.source_remove(self.event_id)
                    self.event_id = None
                self.sock_cmd.close()
            self.sock_cmd = None
         
            return True
        
        self.timeout_count += 1
        self.img_1m += self.img_1s
    
        fd = open(DIRECTORY + "spykee-%s-%d.jpg" % (self.robot_id, self.img_counter), "wb")
        self.img_counter += 1
        fd.write(self.img)
        fd.close()
        
        if self.timeout_count == FPS_UPDATE:
            self.timeout_count = 0
            (delta_1m, self.last_1m_timeout) = self.elapsed_time(self.last_1m_timeout)
            self.fps_1m = self.img_1m/delta_1m
            self.img_1m = 0
        
        (delta, self.last_timeout) = self.elapsed_time(self.last_timeout)
        fps_1s = self.img_1s/delta
        
        if self.do_fps:
            self.robot_fps.set_label("%.2f/%.2f" % (fps_1s, self.fps_1m))
            if self.timeout_count == 0:
                iter = self.log_buffer.get_start_iter()
                self.log_buffer.insert(iter, "(" + self.robot_id + ") fps: %.2f" % (self.fps_1m) +"\n")
        self.img_1s = 0
        return True
        
    def discover_cb(self, source, condition):
        (data, robot_address) = source.recvfrom(1024)
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, 0)
        sock.sendto("magic\0", robot_address)
        sock.close()
        return True
    
    def cmd_cb(self, source, condition):
        (data, address) = source.recvfrom(1)
        return True
    
    def cb(self, source, condition):
        (data, robot_address) = source.recvfrom(1024*25)
        type = data[0]
        len = ord(data[1])
        if self.robot_id == None:
            self.elapsed_time_init()
            self.img_1s = 0
            self.img_1m = 0
            self.img_counter = 0
            self.robot_id = data[2:len+1]
            self.robot_ip.set_label(robot_address[0])
            iter = self.log_buffer.get_start_iter()
            self.log_buffer.insert(iter, "(" + self.robot_id + ") connection\n")
            self.robot_uid.set_label(self.robot_id)
            self.audio_data = ""
            if self.sock_cmd:
                self.sock_cmd.close()
            try:
                self.sock_cmd = socket.socket(socket.AF_INET, socket.SOCK_STREAM, 0)
                self.sock_cmd.connect((robot_address[0], 1234))
                self.event_id = gobject.io_add_watch(self.sock_cmd, gobject.IO_IN, self.cmd_cb)
                self.sock_cmd.send('m')
            except:
                print "socket error:", sys.exc_info()[0]
            
        if type == 'v':
            self.img = data[2+len:]
            self.img_1s += 1
        elif type == 'a':
            self.audio_data += data[2+len:]
            
        return True


if __name__ == "__main__":
    wind = wdw()
    gtk.main()
    
    
