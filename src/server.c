#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include "../inc/Client.h"
/*
 * Bu mimari degisikli ile artik mimari single_threaded ve non-blocking calisiyor(stevens)
 * 
 * todo: freebds/macos icin kqueue denenecek.
 * */
#define MAX_CLIENTS (FD_SETSIZE - 4)

/* interrupt altinda guvenli yazma islemi yapabilmemiz icin atomiklik garanti ediliyor
 * main icerisinde bu degerle ilgili bir atama islemi yapmadigimizdan volatile ile 
 * optimizasyon yapilirsa silinmemesi/degistirilmemesini sagliyoruz.
 * */
static volatile sig_atomic_t running = 1; 

/*
 *  CTRL+C signal_interrupt geldigi taktirde server'i kapatiyoruz.
 * */
static void handle_sigint(int signo)
{
    (void)signo;
    running = 0;
}

/* soketi O_NONBLOCK moduna geciriyoruz veri yoksa read/write fonksiyonlari EAGAIN donecek, beklemeyecek.
 * nonblocking:)
 * fcntl -> file control demek yeni ogrendim:) 
 * */
static int
set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0); /* file descriptorun status flagini aliyoruz F_GETFL*/
    if(flags < 0){ return -1; }

    return fcntl(fd, F_SETFL, flags | O_NONBLOCK); /* O_NONBLOCK u enjekte ediyoruz.*/
}

/* listen soketin olusturulmasi 
 * tek fark nonblocking'i fonksiyon olarak tanimladigimiz icin
 * iceride onu kullaniyoruz.
 * */
static int create_listening_socket(int port_number)
{
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if(server_fd < 0) { perror("socket hatasi."); return -1; }

    /* address already in use sorununu cozmek icin */
    int opt = 1;
    if(setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0){
        perror("setsockopt hatasi");
        close(server_fd);
        return -2;
    }

    if(set_nonblocking(server_fd) < 0){
        perror("set_nonblocking(server_fd)");
        close(server_fd);
        return -3;
    }

    struct sockaddr_in addr;
    bzero((void*)&addr, sizeof(struct sockaddr_in));
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port_number);


    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind hatasi");
        close(server_fd);
        return -4;
    }
    
    /* ikinci parametre backlog, accept oncesi bekleme kuyrugu
     * surekli unutuyorum -> bak stevens chapter 4.5
     * SOMAXCONN isletim sistemine gore degisiyordu solaris/bsd/linux farkli...
     * */
    if (listen(server_fd, SOMAXCONN) < 0) {
        perror("listen hatasi");
        close(server_fd);
        return -5;
    }

    return server_fd;

}

static void accept_new_client(int server_fd, Client* clients, int max_clients, fd_set* master_read_fds, int* max_fd)
{
    /* while ile kuyrukta kim var kim yok aliyoruz! tekil alma islemi yok hepsini aliyoruz...*/
    while(1){
        /* struct sockaddr_storage cliaddr;, oneri ama icime sinmedi ipv6 ve unix domaini de kapsiyor genis wrapper*/
        struct sockaddr_in cliaddr;
        socklen_t clilen = sizeof(cliaddr);
    
        /* bloklamiyor, bloklamiyor, .... server_fd daha onceden O_NONBLOCK olmali.*/
        int client_fd = accept(server_fd, (struct sockaddr*)&cliaddr, &clilen);
        if(client_fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                break;
            }
            perror("accept hatasi");
            break;
        }

        /* FD_SETSIZE in siniri asmamasi gerekiyor */
        if(client_fd >= FD_SETSIZE){
            fprintf(stderr, "[!] client_fd (%d) > FD_SETSIZE, baglanti kabul edilmedi.\n", client_fd);
            close(client_fd);
            continue;
        }
        
        /* yeni kayda alinan fd'nin non-blocking moda gecirilmesi */
        if(set_nonblocking(client_fd) < 0){ 
            perror("set_nonblocking(client_fd)");
            close(client_fd);
            continue;
        }

        /* client havuzunda bos bir yer ariyrouz */
        int slot = -1;
        for(int i = 0; i < max_clients; i++){
            if(clients[i].fd == -1)
            {
                slot = i;
                break;
            }
        }

        if(slot == -1)
        {
            fprintf(stderr, "Sunucu dolu!\n");
            close(client_fd);
            continue;
        }

        /* bulunan slotu baslatiyoruz */
        client_init(&clients[slot], client_fd);
        FD_SET(client_fd, master_read_fds);

        if(client_fd >= *max_fd)
        {
            *max_fd = client_fd;
        }
    }
}

void server_run(int port, const char* www_dir)
{
    signal(SIGPIPE, SIG_IGN); /* client cokerse, write aninda SIGPIPE yiyip cokmemek icin, yine stevens baba */
    signal(SIGINT, handle_sigint);
    
    /* yoruma gerek yok */
    int server_fd = create_listening_socket(port);
    if(server_fd < 0){return;}
    
    /*macos stackte 8MB ayiriyor 1000tane client 12Mb ettigi icin sistem stackoverflow yiyor
     * heap'e gectik o yuzden.
     */
    Client *clients = calloc(MAX_CLIENTS, sizeof(Client));
    if (!clients) {
        perror("calloc");
        close(server_fd);
        return;
    }
    
    /* tum clientlar bosta basliyor */
    for(int i = 0; i < MAX_CLIENTS; i++)
    {
        clients[i].fd = -1;
        clients[i].file_fd = -1;
        clients[i].state = CLIENT_STATE_CLOSED;
    }
    
    /*
     * burada read ve write i ayirmamizin mantigi
     * write buffer i surekli bos oldugu icin surekli event basiyor 
     * o yuzden write halinde olmayan islemleri read_fds uzerinde tutuyorum.
     * fd bit pozisyonlari ayni numarali file descriptor u tutuyor!!( 1024+1024 diye bi olay yok.)
     * */
    fd_set master_read_fds;
    fd_set master_write_fds;
    FD_ZERO(&master_read_fds);
    FD_ZERO(&master_write_fds);

    FD_SET(server_fd, &master_read_fds);
    int max_fd = server_fd;

    printf("[+]Http server %d portunu dinlemeye basladi.\n", port);

    while(running){
        /* islemler sonucunda degisiyorlar bu yuzden reload yapmak lazim */
        fd_set read_fds = master_read_fds;
        fd_set write_fds = master_write_fds;
    
        /* burada donus degeri hazir olan fd'sayisi */
        int ready = select(max_fd + 1, &read_fds, &write_fds, NULL, NULL);
        if(ready < 0){
            if(errno == EINTR) {continue;}
            perror("select hatasi");
            break;
        }


        /* yeni baglanti istegi var ise */
        /* aklin karismasin burada server_fd konumuna bakiyoruz */
        if(FD_ISSET(server_fd, &read_fds)){
            accept_new_client(server_fd, clients, MAX_CLIENTS, &master_read_fds, &max_fd);
        }

        /* hali hazirda calisan istemcilerin ihtiyaclarinin karsilanmasi */
        for(int i = 0; i < MAX_CLIENTS; i++){
            Client* c = &clients[i];

            if(c->fd == -1){ continue; }

            /* istegin okunmasu */
            if(c->state == CLIENT_STATE_READING && FD_ISSET(c->fd, &read_fds)){
                client_handle_read(c, www_dir);

                /* istek tamamlandi, yanit hazirlandi simdi yazma yapilacak */
                /* her turlu header response olarak dondugunden */
                if(c->state == CLIENT_STATE_WRITING_HEADER){
                    FD_CLR(c->fd, &master_read_fds);
                    FD_SET(c->fd, &master_write_fds);
                }
            }

            /* yanit gonderme asamasi */
            if(((c->state == CLIENT_STATE_WRITING_HEADER) || (c->state == CLIENT_STATE_WRITING_BODY)) && FD_ISSET(c->fd, &write_fds)){
                client_handle_write(c);
            } 

            /* hata olustuysa veya islem tamamlandiysa slotu sil */
            /* burada iyi yapilandirilmis bir hata yonetimi yok o yuzden her turlu closed'a dusecek */
            /* sonraki asamalarda aklina gelirse genel hata yonetimi ekleyip burayi duzelt */
            if(c->state == CLIENT_STATE_CLOSED)
            {
                FD_CLR(c->fd, &master_read_fds);
                FD_CLR(c->fd, &master_write_fds);
                client_reset(c);
            }
        }

    }
    
    /* running = 0 oldu. yaniii SIGINT tetiklendi. */
    printf("Sunucu kapatiliyor.\n");
    for(int i = 0; i < MAX_CLIENTS; i++){
        if(clients[i].fd != -1){
            client_reset(&clients[i]); /* ilgili metoda, close koyduk yani fd ler kapanacak.*/
        }
    }

    free(clients); /*stack patladigi icin, clients artik heap uzerinde*/
    close(server_fd);
}
