CC      = gcc
CFLAGS  = -g -Wall

MQTT    = mqtt/decoder.o mqtt/encoder.o mqtt/validator.o
UTIL    = util/logger.o util/net.o
CLIENT  = client/client.o

# broker/broker.c に main を書いたら broker/broker を追加する
TARGETS = test/client_connect_test

all: $(TARGETS)

test/client_connect_test: test/client_connect_test.o $(CLIENT) $(MQTT) $(UTIL)
	$(CC) -o $@ $^

broker/broker: broker/broker.o $(MQTT) $(UTIL)
	$(CC) -o $@ $^

# 接続テストを実行する (127.0.0.1:1883 でブローカーを起動しておくこと)
test: test/client_connect_test
	./test/client_connect_test

# サブディレクトリの .c も同じ場所に .o を作る
%.o: %.c
	$(CC) -c $(CFLAGS) -o $@ $<

# ヘッダ依存 (mqtt.h は mqtt/ の全ヘッダを、client.h は mqtt.h を include している)
PACKET_H = mqtt/packet.h
MQTT_H   = mqtt/mqtt.h mqtt/decoder.h mqtt/encoder.h mqtt/validator.h $(PACKET_H)
CLIENT_H = client/client.h $(MQTT_H)

mqtt/decoder.o:   mqtt/decoder.h mqtt/validator.h $(PACKET_H)
mqtt/encoder.o:   mqtt/encoder.h $(PACKET_H)
mqtt/validator.o: mqtt/validator.h $(PACKET_H)
util/logger.o:    util/logger.h
util/net.o:       util/net.h util/logger.h
client/client.o:  $(CLIENT_H) util/net.h util/logger.h
test/client_connect_test.o: $(CLIENT_H)

clean:
	rm -f $(TARGETS) broker/broker broker/*.o client/*.o mqtt/*.o test/*.o util/*.o

.PHONY: all test clean
