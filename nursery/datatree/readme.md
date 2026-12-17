# Data Tree

This is an idea of a very simple, but very deep interface for data storage / retrieval / querying.
The inspiration was the mechanism behind the `open()` simplicity and depth. 

Main points are:

* Data is a tree format, queried with one function passing something like a jquery
* Both maps and arrays are supported as data type, akin to json objects
* Some types are supported
* Data is created by a constructor function, could be in memory, in disk, in directory, on the web, in a tree-like database etc.
* The aims are:
  * to treat the data as the first class citizen,
  * allow infinite amount of data to be stored/retrieved
  * ?
* Main functionality described below

```c
  create_datatree_in_memory()
  create_datatree_in_database()
  create_datatree_in_filesystem()
  create_datatree_on_web()

  open_datatree_in_database()
  open_datatree_in_filesystem()
  open_datatree_on_web() // some API

  struct DataTree { ... }
  enum   DataType { DT_STRING, DT_INT, DT_UNSIGNED, DT_BOOLEAN, DT_BINARY }
  struct DataNode { DataType type; union { const char *str; int i; } per_type; }
  enum DataResult { DR_NOT_FOUND, DR_ERROR,  }

  // generic functions
  int  datatree_set(DataTree *dt, const char *path, const DataNode *node)  // appends or replaces data
  bool datatree_has(DataTree *dt, const char *path)                        // checks if branch or leaf exists
  int  datatree_get(DataTree *dt, const char *path, DataNode *node)        // retrieves data or default value
  int  datatree_delete(DataTree *dt, const char *path)                     // deletes branch or leaf
  
  // fast node access / enumeration / exploration functions
  int datatree_read_first(DataTree *dt, const char *path, DataNode *target)
  int datatree_read_next(DataTree *dt, int read_session, DataNode *current, DataNode *target)
  int datatree_read_close(DataTree *dt, int read_session, DataNode *current)

  // strongly typed set value
  int  datatree_seti(DataTree *dt, const char *path, int i)
  int  datatree_setz(DataTree *dt, const char *path, size_t s)
  int  datatree_setu(DataTree *dt, const char *path, unsigned u)
  int  datatree_sets(DataTree *dt, const char *path, const char *str)
  int  datatree_setb(DataTree *dt, const char *path, bool b)
  int  datatree_setbin(DataTree *dt, const char *path, const void *binary, size_t size)

  // strongly typed get value
  int  datatree_geti(DataTree *dt, const char *path, int *i, int default_value)
  int  datatree_getz(DataTree *dt, const char *path, size_t *s, size_t default_value)
  int  datatree_getu(DataTree *dt, const char *path, unsigned *u, unsigned default_value)
  int  datatree_gets(DataTree *dt, const char *path, char *str, size_t str_capacity, const char *default_value)
  int  datatree_getb(DataTree *dt, const char *path, bool *b, bool default_value)
  int  datatree_getbin(DataTree *dt, const char *path, void *binary, size_t *size, size_t bin_capacity, void *default_value, size_t default_size)

```

