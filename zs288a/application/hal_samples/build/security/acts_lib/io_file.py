

class ioFile:
    
    __FILE_INSTANCE = 0
    __all_data = ""
    def __init__(self):
        return
    
    def open(self, file_name):
        self.__FILE_INSTANCE = open(file_name, 'rb+')
        self.__FILE_INSTANCE.seek(0, 0)
        self.__all_data = self.__FILE_INSTANCE.read()
        return
    
    def read(self, pos, len):
        return self.__all_data[pos:pos+len]

    def modify(self, pos, data):

        self.__FILE_INSTANCE.seek(pos, 0)
        self.__FILE_INSTANCE.write(data)
        return
    
    def write(self, pos, data):
        new_data = ""
        new_data = self.__all_data[:pos] + data + self.__all_data[pos:]
        self.__all_data = new_data
        self.__FILE_INSTANCE.seek(0, 0)
        self.__FILE_INSTANCE.write(new_data)
        return 
    
    def close(self):
        self.__FILE_INSTANCE.close()
        return 
    
    