SingleSplit:='------------------------------------------------------------------------------------------------------------------------------------------------------'
DoubleSplit:="======================================================================================================================================================"

.SUFFIXES:.o .cxx 
# enforce execute | ignore old object(s)
.PHONY:clean cleano all install

HOMEDIR:=$(HOME)

CC:=g++ -D_LINUX_ -fpermissive
#CC+=$(REGISTER) -Wl,-rpath=/usr/lib/x86_64-linux-gnu/
#generate dynamic linking lib
#CC=g++  -g -shared -fPIC -D_LINUX_  -fpermissive
# 
C++FLAGS:=-Wall -Wextra
# 调试
C++FLAGS+=-O2
# 自动依赖追踪
C++FLAGS+=-MMD -MP
# 在支持C++11的操作系统中,打开如下宏定义后,重新进行编译和投运
C++FLAGS+=-D_CPLUSPLUS11_

C++FLAGS+=-D_MESSAGE_

LDFLAGS:=-lpthread

THREADFLAGS:=-j$(shell nproc)

MAKEFLAGS+=--output-sync=recurse --no-print-directory

TARGET:=netEC netES

INCDIR=-I.

ProgramC=netEC

ProgramS=netES

ALLBIN=$(ProgramC) $(ProgramS)
#
all:
	@echo $(DoubleSplit)
	$(MAKE) clean

	$(MAKE) $(THREADFLAGS) $(ALLBIN)
	@echo $(DoubleSplit)
	@date
	@echo $(DoubleSplit)

# 修改 GeneralObject 行，加入 util.o stats.o parameterAnalysis.o
GeneralObject = stringService.o timeService.o capabilityService.o epollService.o util.o stats.o parameterAnalysis.o

# .c.o .cxx.o:
# 	$(CC) $(C++FLAGS) $(INCDIR) -c $<
%.o:%.cxx
	@echo $(DoubleSplit)
	$(CC) $(C++FLAGS) -c $< -o $@
	@echo $(SingleSplit)
	@echo "[$@] has been compiled!"
# net evaluation client
ProgramCObject=$(ProgramC).o
$(ProgramC):$(GeneralObject) $(ProgramCObject)
	@echo $(DoubleSplit)
	$(CC) $(C++FLAGS) -o $(ProgramC) $(GeneralObject) $(ProgramCObject) $(LDFLAGS)
	@echo $(SingleSplit)
	@echo "[$@] has been compiled!"
	@# @echo $(SingleSplit) # icmp only
	@# @sudo setcap cap_net_raw+ep $@ # icmp only
# net evaluation server
ProgramSObject=$(ProgramS).o
$(ProgramS):$(GeneralObject) $(ProgramSObject)
	@echo $(DoubleSplit)
	$(CC) $(C++FLAGS) -o $(ProgramS) $(GeneralObject) $(ProgramSObject) $(LDFLAGS)
	@echo $(SingleSplit)
	@echo "[$@] has been compiled!"
	@# @echo $(SingleSplit) # icmp only
	@# @sudo setcap cap_net_raw+ep $@ # icmp only

cleano:
	@echo $(DoubleSplit)
	rm -f *.o *.d core-*
	@echo $(SingleSplit)
	
clean: cleano
	rm -f $(ALLBIN) 
	@echo $(DoubleSplit)

install:all
	cp -p $(ALLBIN) $(HOMEDIR)/bin

ins:install
# 
-include $(wildcard *.d) 