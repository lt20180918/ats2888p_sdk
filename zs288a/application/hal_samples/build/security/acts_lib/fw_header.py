
import os
import sys
import struct
from acts_lib.io_file import ioFile

class FW_HEADER:

    __CLASS_SELF_FW_NAME__ = 0
    __CLASS_SELF_FW_DATA__ = b""

    h_magic0 = 0
    h_magic1 = 0
    h_load_addr = 0
    h_name = 0
    h_run_addr = 0
    h_img_size = 0
    h_img_chksum = 0
    h_hdr_chksum = 0
    h_header_size = 0
    h_ptlv_size = 0
    h_tlv_size = 0
    h_version = 0
    h_flags = 0

    DEF_NEW_HEADER_SIZE = 512
    DEF_OLD_HEADER_SIZE = 56
    IMAGE_HEADER_MG0=0x48544341
    IMAGE_HEADER_MG1=0x41435448

    def __init__(self, FW_name):
        self.__CLASS_SELF_FW_NAME__ = FW_name
        with open(self.__CLASS_SELF_FW_NAME__, 'rb') as f:
            f.seek(0x0, 0)
            data = f.read(48)
            self.h_magic0,\
            self.h_magic1,\
            self.h_load_addr,\
            self.h_name,\
            self.h_run_addr,\
            self.h_img_size,\
            self.h_img_chksum,\
            self.h_hdr_chksum,\
            self.h_header_size,\
            self.h_ptlv_size,\
            self.h_tlv_size,\
            self.h_version,\
            self.h_flags\
            = struct.unpack('III8sIIIIHHHHI',data)
            f.close()
        return    

    def format(self, head_size = "512"):

        print(self.__CLASS_SELF_FW_NAME__)
        
        i_head_size = int(head_size)
        
        if self.h_header_size == 0:
            self.h_header_size = i_head_size    #self.DEF_NEW_HEADER_SIZE
        
        __IMAGE_START_OFFSET__ = self.h_header_size
        __IMAGE_ENTRT_OFFSET__ = __IMAGE_START_OFFSET__ + 4

        with open(self.__CLASS_SELF_FW_NAME__, 'rb') as f:
            f.seek(__IMAGE_ENTRT_OFFSET__, 0)
            data = f.read(4)
            i_run_addr = struct.unpack('I', data)[0]
            f.close()
        
        self.h_magic0 = self.IMAGE_HEADER_MG0
        self.h_magic1 = self.IMAGE_HEADER_MG1
        self.h_run_addr = i_run_addr
        self.h_load_addr = i_run_addr
        self.h_header_size = i_head_size    #self.DEF_NEW_HEADER_SIZE
        self.h_tlv_size = 65535
        self.h_ptlv_size = 0
        self.h_img_size = os.path.getsize(self.__CLASS_SELF_FW_NAME__) - self.h_header_size    
        self.h_version = 0
        self.h_flags = 0    
        self.h_name = bytes(os.path.split(self.__CLASS_SELF_FW_NAME__)[-1], 'utf-8')
        return 

    def save(self):
        with open(self.__CLASS_SELF_FW_NAME__, 'rb+') as f:
            f.seek(0,0)
            data = struct.pack('III8sIIIIHHHHI',\
                                self.h_magic0,\
                                self.h_magic1,\
                                self.h_load_addr,\
                                self.h_name,\
                                self.h_run_addr,\
                                self.h_img_size,\
                                self.h_img_chksum,\
                                self.h_hdr_chksum,\
                                self.h_header_size,\
                                self.h_ptlv_size,\
                                self.h_tlv_size,\
                                self.h_version,\
                                self.h_flags )
            f.write(data)
            f.close()
        return

    def get_tlv_start(self):
        return self.h_header_size + self.h_img_size + self.h_ptlv_size

    def get_ptlv_start(self):
        return self.h_header_size + self.h_img_size

    def log(self, *args):
        tuple_str = ' '.join(map(str, args))
        print("[",__class__.__name__,"]",tuple_str)
        return