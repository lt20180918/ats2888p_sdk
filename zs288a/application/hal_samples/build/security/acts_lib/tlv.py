import struct
from acts_lib.io_file import ioFile

class FW_TLV:

    TLV_START = 0
    TLV_SIZE  = 0
    TLV_MODE  = 0
    TLV_ITEM_COUNT = 0
    TLV_END_POS    = 0
    TLV_ITEM = []
    ORIGIN_ALL_DATA = 0
    FILE_NAME = 0

    IMAGE_TLV_PUBKEY=0x2
    IMAGE_TLV_RSA2048_PSS=0x08
    IMAGE_TLV_PUBKEY_BROM=0x10
    IMAGE_TLV_UUID_PSS=0x12
    IMAGE_TLV_CLIENT_PSS=0x14
    BINARY_BLOCK_SIZE_ALIGN = 512
    IMAGE_TLV_BOOTINI=0x1000
    IMAGE_TLV_NANDID=0x2000
    IMAGE_F_ENCRYPTED=0x04
    IMAGE_TLV_NORMAL = 0x5935
    IMAGE_TLV_PROTECT = 0x593a
    
    def __init__(self, tlv_mode, file_name, tlv_start, tlv_size):
 
        with open(file_name, 'rb+') as f:
            all_data = f.read()
            f.close()

        all_data_len = len(all_data)
        data = all_data

        self.TLV_MODE = tlv_mode
        self.TLV_START = tlv_start
        self.ORIGIN_ALL_DATA = data
        self.FILE_NAME = file_name

        if all_data_len == tlv_start or tlv_size == 0x0:
            self.log("format tlv part")

            if tlv_size == 0:
                self.log("detect it is a ptlv format process")

            iof = ioFile()
            iof.open(file_name)
            #self.log(file_name, hex(self.TLV_MODE), hex(tlv_start))
            wdata = struct.pack("hh", self.TLV_MODE, 0x0)
            iof.write(tlv_start, wdata)
            self.TLV_SIZE = 0x0
            iof.close()
            return

        TLV_MG,TLV_TOT_SIZE = struct.unpack('hh', all_data[tlv_start:tlv_start+4])

        self.TLV_SIZE = TLV_TOT_SIZE

        if TLV_TOT_SIZE == 0x0:
            self.log("detect good tlv header, but no any data")
            return

        if TLV_MG != self.IMAGE_TLV_NORMAL and TLV_MG != self.IMAGE_TLV_PROTECT:
            self.log("tlv header bad magic")
            return

        #self.log(hex(all_data_len), hex(TLV_MG), TLV_TOT_SIZE, hex(tlv_start))
        return
    
    def __str__(self):
        for i in self.TLV_ITEM:
            self.log(i)
        return ""
    
    def add(self, data, item_type):

        tlv_new_data_len = len(data)

        io = ioFile()
        io.open(self.FILE_NAME)
        tlv_new_data_type = item_type
        new_data = struct.pack('hh', tlv_new_data_type, tlv_new_data_len)
        new_data += data
        io.write(self.TLV_START+self.TLV_SIZE+4, new_data)
        io.close()

        io = ioFile()
        io.open(self.FILE_NAME)
        self.TLV_SIZE = self.TLV_SIZE + tlv_new_data_len + 4
        tmp = struct.pack("h",  self.TLV_SIZE)
        io.modify(self.TLV_START+2, tmp)
        io.close()
        return

    def get_tlv_info(self):

        next_item_type = self.TLV_START + 4
        next_item_len  = next_item_type + 4
        TLV_TOT_SIZE = self.TLV_SIZE
        count = 0
        while count < TLV_TOT_SIZE:
            TLV_ITEM_TYPE,TLV_ITEM_LEN = struct.unpack('hh', self.ORIGIN_ALL_DATA[next_item_type:next_item_len])
            next_item_type = next_item_type + TLV_ITEM_LEN + 4
            next_item_len  = next_item_type + 4
            count = count + TLV_ITEM_LEN + 4 
            self.TLV_ITEM.append([TLV_ITEM_TYPE, TLV_ITEM_LEN])
        

        self.log("print tlv data:")
        cnt = 0
        for it in self.TLV_ITEM:
            print("[",cnt, "]", self.num2str(it[0]), it[1])
            cnt += 1
        return
    
    def num2str(self, num):
        if num == self.IMAGE_TLV_PUBKEY:
            __str = "IMAGE_TLV_PUBKEY"
        elif num == self.IMAGE_TLV_RSA2048_PSS:
            __str = "IMAGE_TLV_RSA2048_PSS"
        elif num == self.IMAGE_TLV_PUBKEY_BROM:
            __str = "IMAGE_TLV_PUBKEY_BROM"
        elif num == self.IMAGE_TLV_UUID_PSS:
            __str = "IMAGE_TLV_UUID_PSS"
        elif num == self.IMAGE_TLV_CLIENT_PSS:
            __str = "IMAGE_TLV_CLIENT_PSS"
        elif num == self.IMAGE_TLV_BOOTINI:
            __str = "IMAGE_TLV_BOOTINI"
        elif num == self.IMAGE_TLV_NANDID:
            __str = "IMAGE_TLV_NANDID"
        else:
            __str = "UNKNOWN TYPE"
        return __str 

    def log(self, *args):
        tuple_str = ' '.join(map(str, args))
        print("[",__class__.__name__,"]",tuple_str)
        return


