#include <iostream>
#include <string>
#include <chrono>
#include <windows.h>
#include <vector>
#include <fstream>
#include "sqlite3.h"
#include <sodium.h>

const std::string NOMEARQ = "../usuarios.db";

struct Usuario{
    std::string nome;
    std::string senha;
};

std::vector<Usuario> preencheUsuarios(std::string NOMEARQ){
    std::vector<Usuario> usuarios;

    // sqlite3: tipo que representa o banco aberto
    sqlite3* db = nullptr;
    // sqlite3_stmt: tipo que representa um comando SQL preparado
    sqlite3_stmt* stmt = nullptr;
    const char* sql = "SELECT nome, senha FROM usuarios;"; // SELECT das colunas nome e senha

    // sqlite3_open_v2: abre o arquivo e guarda a conexão em db.
    //   &db: onde guardar | SQLITE_OPEN_READWRITE: ler e escrever,
    //   sem criar um banco vazio se o arquivo não existir
    // sqlite3_prepare_v2: transforma o texto SQL em stmt.
    //   -1: leia o texto até o fim
    // SQLITE_OK: código de "deu certo"
    if (sqlite3_open_v2(NOMEARQ.c_str(), &db, SQLITE_OPEN_READWRITE, nullptr) != SQLITE_OK ||
        sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK){
        // sqlite3_errmsg: texto explicando o último erro
        std::cerr << "Erro no banco: " << sqlite3_errmsg(db) << "\n";
        sqlite3_close(db);
        return usuarios;
    }

    // sqlite3_step: executa e avança para a próxima linha.
    // SQLITE_ROW: veio uma linha; quando acabam, o while para
    while (sqlite3_step(stmt) == SQLITE_ROW){
        Usuario u;
        // sqlite3_column_text: texto de uma coluna da linha atual.
        // A contagem começa em 0: 0 = nome, 1 = senha
        u.nome  = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        u.senha = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        usuarios.push_back(u);
    }

    // sqlite3_finalize: libera o comando preparado
    sqlite3_finalize(stmt);
    // sqlite3_close: fecha o banco
    sqlite3_close(db);
    return usuarios;
}


void adicionarUsuarioNoCsv(std::string NOMEARQ, Usuario novousuario){
    sqlite3* db = nullptr;
    sqlite3_stmt* stmt = nullptr;
    // cada ? é um espaço a preencher depois
    const char* sql = "INSERT INTO usuarios (nome, senha) VALUES (?, ?);";

    if (sqlite3_open_v2(NOMEARQ.c_str(), &db, SQLITE_OPEN_READWRITE, nullptr) != SQLITE_OK ||
        sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK){
        std::cerr << "Erro no banco: " << sqlite3_errmsg(db) << "\n";
        sqlite3_close(db);
        return;
    }

   sqlite3_bind_text(stmt, 1, novousuario.nome.c_str(), -1, SQLITE_TRANSIENT);
   sqlite3_bind_text(stmt, 2, novousuario.senha.c_str(), -1, SQLITE_TRANSIENT); 

    // no INSERT não há linhas para ler: SQLITE_DONE é "terminei"
    if (sqlite3_step(stmt) != SQLITE_DONE){
        std::cerr << "Erro ao salvar: " << sqlite3_errmsg(db) << "\n";
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

int buscaposusuario(const std::vector<Usuario>& usuarios, const std::string usuariopreenchido){ //em fase de construção 
    for (unsigned int i =0; i < usuarios.size(); ++i){
        if (usuarios[i].nome == usuariopreenchido){
            return i;
        }    
    } 
    return -1;
}

bool tentasenha(const std::vector<Usuario>& usuarios, const std::string senhapreenchida, int P){
    return crypto_pwhash_str_verify(
        usuarios[P].senha.c_str(),
        senhapreenchida.c_str(),
        senhapreenchida.size()) == 0;   // 0 = senha correta
}

void cadastrarusuario(std::vector<Usuario>& usuarios){
        std::string usuariopreenchido;
        std::string senhapreenchida;
        std::string repetirsenha;

        while(true){
        std::cout << "(Aperte z para voltar ao menu.)\n Favor digitar nome para o usuário. \n";
        std::cin >> usuariopreenchido;

        if (usuariopreenchido == "z"){
            return;
        }

        if (buscaposusuario(usuarios, usuariopreenchido)!= -1){
        std::cout << "Esse usuário já existe. \n";
        continue;
        }

        Usuario novousuario;
        novousuario.nome = usuariopreenchido;

        std::cout << "(Aperte z para voltar e modificar o valor do usuário.)\nDigite sua senha. \n ";
        std::cin >> senhapreenchida;

        if (senhapreenchida == "z"){
            continue;
        }

        std::cout << "Digite sua senha novamente. \n";
        std::cin >> repetirsenha;

        if (senhapreenchida == repetirsenha){

            char hash[crypto_pwhash_STRBYTES]; // espaço onde o hash será escrito

         if (crypto_pwhash_str(hash, senhapreenchida.c_str(), senhapreenchida.size(),
            crypto_pwhash_OPSLIMIT_INTERACTIVE,
            crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0){
            std::cerr << "Erro ao gerar o hash. \n";
            return;
                }

                novousuario.senha = hash;

                usuarios.push_back(novousuario);
                adicionarUsuarioNoCsv(NOMEARQ, novousuario);

                std::cout <<"Usuário criado com sucesso! \n";
                return;
        }
        else{
                std::cerr << "As senhas são diferentes. \n";
                continue;
        }
    }
}

bool fazerlogin(std::vector<Usuario>& usuarios){
    std::string usuariopreenchido;
    std::string senhapreenchida;
    std::string repetirsenha;

    while(true){

    int tentativas {0};
    int P {-1};
    bool T = false;
    std::cout << "(Aperte n para voltar ao menu.)\n";
    do {
        std::cout << "Digite o usuário: \n";
        std::cin >> usuariopreenchido;
        if (usuariopreenchido == "n"){
            return false;
        }

        P = buscaposusuario(usuarios, usuariopreenchido);
        
        if(P == -1){
            std::cout << "Usuário não encontrado. \n";
            tentativas++;
        }
    } while ((P == -1) and (tentativas<3));
    
    if (tentativas==3){
        std::cerr << "Limite de tentativas excedido. Espere 5 segundos para repetir. \n";
        Sleep(5000);
        continue;
    }

    else { //senha
        while (true){
        tentativas=0;
        std::cout << "(Aperte n para voltar ao menu.)\n";
        do {
        std::cout << "Digite a senha: \n";
        std::cin >> senhapreenchida;
        if (senhapreenchida=="n"){
            return false;
        }

        T = tentasenha(usuarios, senhapreenchida, P);

        if(T == false){
        std::cerr << "Senha incorreta. \n";
        tentativas++;
        }
        }while ((T==false) and (tentativas<3));

        if (tentativas>=3){
            std::cerr << "Limite de tentativas excedido. Espere 5 segundos para repetir. \n";
            Sleep(5000);
            continue;
        }

        if (T==true){
            std::cout << "Login realizado com sucesso. \n";
            return true;
            }
        }
        }
    }
}


int main(){
    
    if (sodium_init() < 0){
    std::cerr << "Erro ao iniciar a libsodium. \n";
    return 1;
}
    
    bool logado = false;
    int opcao=-1;
    std::vector<Usuario>usuarios = preencheUsuarios(NOMEARQ);
    
    do{
    std::cout << "Digite 1 para fazer login ou 2 para cadastrar usuário. \n";
    std::cin >> opcao;

    switch (opcao){
        case 2:
        cadastrarusuario(usuarios);
        break;

        case 1:
        logado=fazerlogin(usuarios);
        break;

        default: 
        std::cout << "Opção inválida";
        break;
    }
} while (!logado);
}

//Antes de rodar o programa, execute no terminal: chcp 65001

