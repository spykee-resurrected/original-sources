#!/usr/bin/env python

# $Id: display_leds.py 1847 2008-04-03 12:51:40Z bagland $ 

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


class wdw:
    def __init__(self):
        #Set the Glade file
        self.gladefile = "display_leds.glade"  
        self.wTree = gtk.glade.XML(self.gladefile)
                
        #connect signal handlers
        self.dic = { "on_main_destroy" : gtk.main_quit,
                      "on_expose_event": self.redraw,
                        }
        self.wTree.signal_autoconnect(self.dic)
        
        
        self.leds = [self.wTree.get_widget("led0").window, self.wTree.get_widget("led1").window, self.wTree.get_widget("led2").window, self.wTree.get_widget("led3").window]
        
        self.red_px = gtk.gdk.pixbuf_new_from_file("red.png")
        self.green_px = gtk.gdk.pixbuf_new_from_file("green.png")
        self.blank_px = gtk.gdk.pixbuf_new_from_file("blank.png")
        
        self.pixbufs = [self.blank_px, self.blank_px, self.blank_px, self.blank_px, self.blank_px]
        
        for i in range(0, len(self.leds)):
            self.leds[i].draw_pixbuf(None, self.pixbufs[i], 0, 0, 0, 0)
        
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, 0)
        self.s.bind(('', 1234))
        gobject.io_add_watch(self.s, gobject.IO_IN, self.cb)

        gobject.timeout_add(30, self.timeout)
        
    def timeout(self):
        self.redraw(None, None)
        return True



    def redraw(self, widget, event):
        for i in range(0, len(self.leds)):
            self.leds[i].draw_pixbuf(None, self.pixbufs[i], 0, 0, 0, 0)
        
    
    def cb(self, source, condition):
        (data, robot_address) = source.recvfrom(1024*25)
        (led, state) = data.split(' ')
        led = int(led)
        
        if state[0:5] == "green":
            px = self.green_px
        elif state[0:3] == "red":
            px = self.red_px
        else:
            px = self.blank_px
        
        self.pixbufs[led] = px
        #self.redraw(None, None)
        
        return True

if __name__ == "__main__":
    wind = wdw()
    gtk.main()
