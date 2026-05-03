#!/usr/bin/env python

# $Id: timemachine.py 1827 2008-03-24 15:15:51Z bagland $ 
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

# $Id: timemachine.py 1827 2008-03-24 15:15:51Z bagland $ 


import socket
import sys
import cairo
import datetime
import gtk, gtk.glade, gtk.gdk, gobject
import pango
import math
import threading
import platform, time, os
import gc

FPS_UPDATE = 30
EXPECTED_FPS = 30
T_PAST = 10
T_PASTER = 60
T_PASTEST = 60*15
HISTORY_SIZE= T_PASTEST * EXPECTED_FPS




class wdw:
    def __init__(self):
        #Set the Glade file
        self.gladefile = "glade/timemachine.glade"  
        self.wTree = gtk.glade.XML(self.gladefile)
        self.img_size = (320,240)
        
        
        #connect signal handlers
        self.dic = { "on_main_destroy" : gtk.main_quit ,
               "on_drawing_area_expose_event": self.redraw,
               }
        self.wTree.signal_autoconnect(self.dic)
        self.drawing_area = self.wTree.get_widget("drawing_area").window
        self.drawing_area_past = self.wTree.get_widget("drawing_area_past").window
        self.drawing_area_paster = self.wTree.get_widget("drawing_area_paster").window
        self.drawing_area_pastest = self.wTree.get_widget("drawing_area_pastest").window
        self.main_window = self.wTree.get_widget("main_window")
        self.status_bar =  self.wTree.get_widget("status_bar")
        self.statud_bar_id = self.status_bar.get_context_id("Bouh")
        
        
        self.do_fps = True
        
        self.pixbuf = gtk.gdk.pixbuf_new_from_file("noconnection.png")
        self.pixbuf_nc = self.pixbuf
        self.pixbuf_past = gtk.gdk.pixbuf_new_from_file("noconnection.png")
        self.pixbuf_paster = gtk.gdk.pixbuf_new_from_file("noconnection.png")
        self.pixbuf_pastest = gtk.gdk.pixbuf_new_from_file("noconnection.png")
        
        self.drawing_area.draw_pixbuf(None, self.pixbuf, 0, 0, 0, 0)
        
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, 0)
        self.s.bind(('', 1234))
        gobject.io_add_watch(self.s, gobject.IO_IN, self.cb)
              
        
        gobject.timeout_add(2000, self.timeout)
        self.img_1s = 0
        self.img_1m = 0
        self.timeout_count = 0
        self.fps_1m = 30.0
            
        self.elapsed_time_init()
        
        self.robot_id = None
        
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
         
    def update_status_bar(self, message):
        self.status_bar.pop(self.statud_bar_id)
        self.status_bar.push(self.statud_bar_id, self.robot_id + "/" + message)
         
                    
    def timeout(self):
        if self.img_1s == 0:
            self.pixbuf = gtk.gdk.pixbuf_new_from_file("noconnection.png")
            self.redraw(None, None)
            self.robot_id = None
            return True
        
        self.timeout_count += 1
        self.img_1m += self.img_1s
        
        if self.timeout_count == FPS_UPDATE:
            self.timeout_count = 0
            (delta_1m, self.last_1m_timeout) = self.elapsed_time(self.last_1m_timeout)
            self.fps_1m = self.img_1m/delta_1m
            self.img_1m = 0
        
        (delta, self.last_timeout) = self.elapsed_time(self.last_timeout)
        fps_1s = self.img_1s/delta
        
        if self.do_fps:
            self.update_status_bar("%.2f/%.2f" % (fps_1s, self.fps_1m))
        self.img_1s = 0
        
        gc.collect()
        return True
        
    def redraw(self, widget, event):
        if ((self.pixbuf.get_width(),self.pixbuf.get_height()) != self.img_size):
            self.main_window.resize(self.pixbuf.get_width(),self.pixbuf.get_height())
            self.img_size = (self.pixbuf.get_width(),self.pixbuf.get_height())
        self.drawing_area.draw_pixbuf(None, self.pixbuf, 0, 0, 0, 0)
        self.drawing_area_past.draw_pixbuf(None, self.pixbuf_past, 0, 0, 0, 0)
        self.drawing_area_paster.draw_pixbuf(None, self.pixbuf_paster, 0, 0, 0, 0)
        self.drawing_area_pastest.draw_pixbuf(None, self.pixbuf_pastest, 0, 0, 0, 0)
    
    def discover_cb(self, source, condition):
        (data, robot_address) = source.recvfrom(1024)
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, 0)
        sock.sendto("magic\0", robot_address)
        sock.close()
        return True
    
    def pixbuf_from_data(self, data):
        fd = open("img.jpg", "wb")
        fd.write(data)
        fd.close()
        try:
            return gtk.gdk.pixbuf_new_from_file_at_size("img.jpg", 320, 240)
        except:
            print "Unexpected error:", sys.exc_info()[0]
            return self.pixbuf_nc
            
    def cb(self, source, condition):
        (data, robot_address) = source.recvfrom(1024*25)
        type = data[0]
        len_packet = ord(data[1])
        if self.robot_id == None:
            self.history = []
            self.elapsed_time_init()
            self.img_1s = 0
            self.img_1m = 0
            self.robot_id = data[2:len_packet+1]
            
        if type == 'v':
            self.history.append(data[2+len_packet:])
            if len(self.history) > HISTORY_SIZE:
                self.history = self.history[1:HISTORY_SIZE+1]
            self.img_1s += 1
                
            self.pixbuf = self.pixbuf_from_data(self.history[-1])
            self.pixbuf_pastest = self.pixbuf_from_data(self.history[0])
            self.pixbuf_paster = self.pixbuf_from_data(self.history[max(len(self.history) - T_PASTER*EXPECTED_FPS, 0)])
            self.pixbuf_past = self.pixbuf_from_data(self.history[max(len(self.history) - T_PAST*EXPECTED_FPS, 0)])
            self.redraw(None, None)  
            
        return True


if __name__ == "__main__":
    wind = wdw()
    gtk.main()
    
    
