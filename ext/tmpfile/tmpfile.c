#include <sys/types.h>
#include <sys/wait.h>

#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

#include "tmpfile.h"


static VALUE myModule;
static VALUE myClass;
static VALUE tmp_unlink(VALUE obj);

static size_t tmp_memsize(const void *ptr)
{
    return sizeof(Tmpfile);
}

// Mark our structure for freeing
static void tmp_mark(void *tf)
{
  //don't need to do anything.
}

// Free a returned structure.
static void tmp_free(void *tf)
{
  if(tf)
  {
    if(((Tmpfile *)tf)->fp)
      fclose(((Tmpfile *)tf)->fp);
    free(tf);
  }
}

// Now need this wrapper to update
// Data_Wrap_Struct to TypedData_Wrap_Struct
// & Data_Get_Struct to TypedData_Get_Struct
static const rb_data_type_t tmp_type = {
    .wrap_struct_name = "Tmpfile",
    .function =
        {
            .dmark = tmp_mark,
            .dfree = tmp_free,
            .dsize = tmp_memsize,
        },
    .flags = RUBY_TYPED_FREE_IMMEDIATELY,
};

// Dynamically allocate our Tmpfile structure
static VALUE tmp_alloc(VALUE klass)
{
Tmpfile *tf = calloc(1, sizeof(Tmpfile));

  // return Data_Wrap_Struct(klass, tmp_mark, tmp_free, tf); //wraps a c struct in
  return TypedData_Wrap_Struct(klass, &tmp_type, tf); // Newer form of Data_Wrap_Struct
  // recover with TypedData_Get_Struct()
}

/*
 * @overload new(filename, flags, unlink: nil)
 *   Class initializer. Opens/Creates file with libc fopen
 *   @param filename [String] Must conform to file system naming rules
 *   @param flags [String] r,w,a,r+,w+,a+ (see fopen flags)
 *   @param unlink [:auto, :no, :now] Optionally set the unlink flag, or immediately unlink the file.
 *     Default is :auto, which deletes the file on close, but will leave the file on a crash.
 *   @return [Tmpfile] tf
 *   @raise [rb_eArgError] File error on open.
 *   @raise [rb_eTypeError] filename or flags not a String
 */
static VALUE tmp_initialize(int argc, VALUE *argv, VALUE obj)
{
VALUE filename, flags;
VALUE kwargs; // keywords passed in
ID kw_ids[1]; // Keyword symbols we accept
VALUE kw_values[1]; // Keyword VALUES we got passed
Tmpfile *tf;
FILE *fp;
char *filename_p, *flags_p;

  // "20:", is 2 required arguments, 0 no unrequired arguments, : key word arguments
  rb_scan_args(argc, argv, "20:", &filename, &flags, &kwargs);
  if(TYPE(filename) != T_STRING)
    rb_raise(rb_eTypeError, "tmp_initialize: Filename should be a String");

  if(TYPE(flags) != T_STRING)
    rb_raise(rb_eTypeError, "tmp_initialize: Flags should be a String");

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct

  // Define keywords we expect to see
  kw_ids[0] = rb_intern("unlink");
  // Extract 1 optional keywords into kw_values, nb. 0 required keywords
  rb_get_kwargs(kwargs, kw_ids, 0, 1, kw_values);


  filename_p = StringValuePtr(filename);
  flags_p = StringValuePtr(flags);
  if( ( fp = fopen(filename_p, flags_p)) == NULL)
    rb_raise(rb_eArgError, "tmp_initialize: %s", strerror(errno));

  tf->fp = fp;
  strcpy(tf->filename, filename_p);
  strcpy(tf->flags, flags_p);

  if (kw_values[0] == Qundef) {
    tf->no_unlink =  0; // Actually the default, as we used calloc, which left this field 0
  } else {
    if (SYMBOL_P(kw_values[0])) {
      if (kw_values[0] == ID2SYM(rb_intern("auto"))) {
          tf->no_unlink = 0; // Default. We will delete the file on closing it (not after a crash though)
      }
      else if (kw_values[0] == ID2SYM(rb_intern("no"))) {
        tf->no_unlink = 1; // File is not deleted on close
      }
      else if (kw_values[0] == ID2SYM(rb_intern("now"))) {
        tf->no_unlink = -1; // We don't need to unlink on close, as we already have.
        if (unlink(filename_p) != 0) // File is deleted from the directory immediately. We still have an open descriptor
          rb_raise(rb_eRuntimeError, "tmp_each_line: Unlink of \"%s\" failed!", filename_p); // need to change error type.
        tf->filename[0] = '\0'; // File is nolonger accessible by name
      } else {
          unlink(filename_p);
          rb_raise( rb_eArgError,  "tmp_initialize: unlink: expected [ :now, :auto, :no ] Got %s", rb_id2name(SYM2ID(kw_values[0])));
      }
    } else {
      unlink(filename_p);
      rb_raise(rb_eArgError, "tmp_initialize: unlink: expected a symbol in [ :now, :auto, :no ] ");
    }
  }

  return obj;
}

/*
 * @overload close(tf)
 *   Close an open tf file
 *   @return [Tmpfile] tf
 */
static VALUE tmp_close(VALUE obj)
{
Tmpfile *tf;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->fp != NULL)
  {
    fclose(tf->fp); //close the file
    tf->fp = NULL;
    if(tf->no_unlink == 0)
      tmp_unlink(obj); //remove the file from disk
  }
  return obj;
}

/*
 * @overload open(filename, flags, &block = nil)
 *   Class method: Tmpfile.new(args), yield tf, Tmpfile.close(tf).
 *   Equivalent to Tmpfile.new, if no block is given
 *   @param filename [String]
 *   @param flags [String] r,w,a,r+,w+,a+ (see fopen flags)
 *   @yield [Tmpfile] tf
 *   @return [Tmpfile] tf
 *   @raise [rb_eArgError] File error on open.
 *   @raise [rb_eTypeError] filename or flags not a String
 */
static VALUE tmp_open(int argc, VALUE *argv, VALUE obj)
{
VALUE nobj = rb_class_new_instance( argc, argv, obj); //new instance of this class.

  if(rb_block_given_p()) //if we have a block.
  { rb_yield(nobj);
    tmp_close(nobj);
  }
  return nobj;
}

/*
 * @overload each_line(tf, &block)
 *   Read each line from a file. Max line size is 8192.
 *   @param tf [Tmpfile] Tmpfile file pointer
 *   @yield [String] each line of the file
 *   @return [Tmpfile] tf
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error, or no block given
 */
static VALUE tmp_each_line(VALUE obj)
{
  Tmpfile *tf;
  char buffer[8196];

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct


  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_each_line: File not open!"); //need to change error type.

  if(rb_block_given_p()) //if we have a block.
  {
    while(fgets(buffer,8192,tf->fp) != NULL) //read the next line.
      rb_yield(rb_str_new2(buffer)); //pass that line to the block.
    //we should have EOF.
    if(feof(tf->fp) == 0) //Then we had an io error, rather than eof.
      rb_raise(rb_eRuntimeError, "tmp_each_line: %s", strerror(errno)); //need to change error type.
  }
  else
    rb_raise(rb_eRuntimeError, "tmp_each_line: no block given"); //need to change error type.

  return obj; //return ourselves.
}

/*
 * @overload gets(tf)
 *   Read a line. Max line size is 8192.
 *   @param tf [Tmpfile] Tmpfile file pointer
 *   @return [String|nil] Read buffer | nil if EOF
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_gets(VALUE obj)
{
  Tmpfile *tf;
  char buffer[8194];

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct

  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_gets: File not open!"); //need to change error type.

  if(fgets(buffer,8192,tf->fp) == NULL) //read the next line.
  {
    if(feof(tf->fp) == 0) //Then we had an io error, rather than eof.
      rb_raise(rb_eRuntimeError, "tmp_gets: %s", strerror(errno)); //need to change error type.
    else
      return Qnil; //nothing more to read.
  }
  return rb_str_new2(buffer); //return the string we just read.
}

/*
 * @overload getc(tf)
 *   Read a single byte.
 *   @param tf [Tmpfile] Tmpfile file pointer
 *   @return [Integer|nil] Read char [0..0xFF] | nil if EOF
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_getc(VALUE obj)
{
  Tmpfile *tf;
  int c;        // Read into int, so we can tell -1 from 0xFF

    // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct

  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_getc: File not open!"); //need to change error type.

  if ((c = fgetc(tf->fp)) == EOF) // read the next byte.
  {
    if(feof(tf->fp) == 0) //Then we had an io error, rather than eof.
      rb_raise(rb_eRuntimeError, "tmp_getc: %s", strerror(errno)); //need to change error type.
    else
      return Qnil; //nothing more to read.
  }
  return INT2FIX((uint8_t) c); // Returns Ruby Integer 255
}

/*
 * @overload puts(tf, strings)
 *   Mimic Ruby puts, adding a '\n' if a string doesn't have one.
 *   Unlike puts, it outputs nothing when no strings are passed in.
 *   @param tf [Tmpfile] Tmpfile file pointer
 *   @param strings [Array<#to_s>] Strings to output
 *   @return [Tmpfile] tf
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_puts(int argc, VALUE *argv, VALUE obj)
{
  Tmpfile *tf;
  int i;
  VALUE tmp;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct

  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_puts: File not open!"); //need to change error type.

  for(i = 0; i < argc; i++)
  {
    char *s;
    int l;

    if(TYPE(argv[i]) == T_STRING)
      s = StringValuePtr(argv[i]);
    else
    { tmp = rb_funcall( argv[i],  rb_intern("to_s"),  0 );
      s = StringValuePtr(tmp);
    }

    l = (int)strlen(s);
    //only output if the string isn't empty.
    if(l && fputs(s, tf->fp) == EOF)
      rb_raise(rb_eRuntimeError, "tmp_puts: %s", strerror(errno)); //need to change error type.
    //Add a new line char if the string didn't end in one.
    if(l && s[l-1] != '\n' && fputs("\n", tf->fp) == EOF)
      rb_raise(rb_eRuntimeError, "tmp_puts: %s", strerror(errno)); //need to change error type.
  }

  return obj;
}

/*
 * @overload putc(tf, byte)
 *   Write a single byte the open File.
 *   Unlike puts, it outputs nothing when no strings are passed in.
 *   @param tf [Tmpfile] Tmpfile file pointer
 *   @param byte [String|Numeric] Uses first byte or Numeric & 0xFF
 *   @return [Integer] The byte we wrote
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 *   @raise [rb_eArgError] if not given a String | Numeric argument
 */
static VALUE tmp_putc(VALUE obj, VALUE arg)
{
  Tmpfile *tf;
  uint8_t first_byte;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct

  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_putc: File not open!"); //need to change error type.

  if (RB_TYPE_P(arg, T_STRING)) {
      if (RSTRING_LEN(arg) == 0) {
          rb_raise(rb_eArgError, "tmp_putc: string cannot be empty");
      }
      first_byte = (uint8_t)RSTRING_PTR(arg)[0];
  } else if (rb_obj_is_kind_of(arg, rb_cNumeric)) {
      // Converts Integer/Float/Numeric to an integer and takes the least significant byte
      first_byte = (uint8_t)(NUM2ULONG(arg) & 0xFF);
  } else {
      rb_raise(rb_eTypeError, "tmp_putc: expected String or Numeric");
  }

  if (putc(first_byte, tf->fp) == EOF)
    rb_raise(rb_eRuntimeError, "tmp_putc: %s", strerror(errno)); //need to change error type.

  return INT2FIX(first_byte);
}

/*
 * @overload print(tf, strings)
 *   Mimic Ruby print.
 *   @param tf [Tmpfile] Tmpfile file pointer
 *   @param strings [Array<#to_s>] Strings to output
 *   @return [Tmpfile] tf
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_print(int argc, VALUE *argv, VALUE obj)
{
  Tmpfile *tf;
  int i;
  VALUE tmp;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct

  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_print: File not open!"); //need to change error type.

  for(i = 0; i < argc; i++)
  {
    char *s;

    if(TYPE(argv[i]) == T_STRING)
      s = StringValuePtr(argv[i]);
    else
    { tmp = rb_funcall( argv[i],  rb_intern("to_s"),  0 );
      s = StringValuePtr(tmp);
    }

    //only output if the string isn't empty.
    if(s[0] != '\0' && fputs(s, tf->fp) == EOF)
      rb_raise(rb_eRuntimeError, "tmp_print: %s", strerror(errno)); //need to change error type.
  }

  return obj;
}

/*
 * @overload seek(tf, byte = 0, whence = IO::SEEK_SET)
 *   Go to a byte in the File (0 origin)
 *   @param tf [Tmpfile] Tmpfile file pointer
 *   @param byte [Integer] destination byte offset
 *   @param whence [IO::SEEK_SET,IO::SEEK_CUR,IO::SEEK_END] destination byte offset
 *   @return [Tmpfile] tf
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_seek(int argc, VALUE *argv, VALUE obj)
{
  Tmpfile *tf;
  VALUE byte_arg;
  VALUE whence_arg;
  int whence;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_seek: File not open!"); //need to change error type.

  if(tf->fp != NULL){
    if(argc == 0) {
      if(fseek(tf->fp, 0, SEEK_SET) == -1)  //go back to the start of the file.
        rb_raise(rb_eRuntimeError, "tmp_seek %s", strerror(errno));
    }
    else {
      //rewind n bytes in the input stream.
      rb_scan_args(argc, argv, "11", &byte_arg, &whence_arg); // 10 is 1 mandatory and 0 optional arguments
      whence = argc == 1 ? SEEK_SET : NUM2INT(whence_arg); // default to seeking to absolute position.
      if(fseek(tf->fp, NUM2INT(byte_arg), whence) == -1)
        rb_raise(rb_eRuntimeError, "tmp_seek %s", strerror(errno));
    }
  }
  return obj;
}

/*
 * @overload seek_end(tf)
 *   Go to the end of the file
 *   @param tf [Tmpfile] Tmpfile file pointer
 *   @return [Tmpfile] tf
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_seek_end(VALUE obj)
{
  Tmpfile *tf;

  //Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_seek_end: File not open!"); //need to change error type.

  if(fseek(tf->fp,0,SEEK_END) == -1)  //go to the end of the file.
    rb_raise(rb_eRuntimeError, "tmp_seek_end.fseek %s", strerror(errno));
  return obj;
}

/*
 * @overload rewind(tf, byte = nil)
 *   Go to the begining of the file, unless byte is given.
 *   If byte is given, then this is equivalent to seek(tf, -byte, I0:::SEEK_CUR)
 *   @param tf [Tmpfile] Tmpfile file pointer
 *   @param byte [Integer|nil] destination byte offset from Current position
 *   @return [Tmpfile] tf
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_rewind(int argc, VALUE *argv, VALUE obj)
{
  Tmpfile *tf;
  VALUE nbytes;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_rewind: File not open!"); //need to change error type.

  if(tf->fp != NULL){
    if(argc == 0) {
      if(fseek(tf->fp, 0, SEEK_SET) == -1)  //go back to the start of the file.
        rb_raise(rb_eRuntimeError, "tmp_rewind.rewind %s", strerror(errno));
    }
    else {
      //rewind n bytes in the input stream.
      rb_scan_args(argc, argv, "10", &nbytes); // 10 is 1 mandatory and 0 optional arguments
      if(fseek(tf->fp, -NUM2INT(nbytes), SEEK_CUR) == -1)
        rb_raise(rb_eRuntimeError, "tmp_rewind.rewind %s", strerror(errno));
    }
  }
  return obj;
}

/*
 * @overload ftell(tf)
 *   File pointer position in bytes (maximum is the files size).
 *   @return [Integer] returns the file descriptor position
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_ftell(VALUE obj)
{
  Tmpfile *tf;
  long pos;

  //Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_ftell: File not open!"); //need to change error type.

  if((pos = ftell(tf->fp)) == -1)  //go to the end of the file.
    rb_raise(rb_eRuntimeError, "tmp_ftell %s", strerror(errno));
  return INT2FIX(pos);
}

/*
 * @overload flush(tf)
 *   Ensure buffered output has been writen to the file
 *   @return [Tmpfile] tf
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_flush(VALUE obj)
{
  Tmpfile *tf;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_flush: File not open!"); //need to change error type.

  if(fflush(tf->fp)  == -1)
    rb_raise(rb_eRuntimeError, "tmp_flush.flush: %s", strerror(errno));
  return obj;
}

/*
 * @overload eof?(tf)
 *   Is the eof flag set.
 *   It wont be, if we just did a seek to the eof.
 *   @return [Boolean] returns true if we just read past the last byte
 *   @raise [rb_eRuntimeError] if tf.fp is not open, has an io error
 */
static VALUE tmp_eof(VALUE obj)
{
  Tmpfile *tf;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->fp == NULL)
    rb_raise(rb_eRuntimeError, "tmp_flush: File not open!"); //need to change error type.

  return feof(tf->fp) == 0 ? Qfalse : Qtrue ;
}

/*
 * @overload no_unlink(tf)
 *   We don't delete the file directory entry on close.
 *   @return [Tmpfile] tf
 */
static VALUE tmp_set_no_unlink(VALUE obj)
{
  Tmpfile *tf;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->no_unlink == -1)
    rb_raise(rb_eRuntimeError, "no_unlink: File has already been deleted!"); //need to change error type.

  tf->no_unlink = 1; // i.e. we do want to unlink on close
  return obj;
}

/*
 * @overload auto_unlink(tf)
 *   We delete the file directory entry on close
 *   @return [Tmpfile] tf
 */
static VALUE tmp_set_unlink(VALUE obj)
{
  Tmpfile *tf;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->no_unlink == -1)
    rb_raise(rb_eRuntimeError, "no_unlink: File has already been deleted!"); //need to change error type.

  tf->no_unlink = 0; // i.e. we do want to unlink on close
  return obj;
}

/*
 * @overload unlink?(tf)
 *   Test to see if the unlink flag is set.
 *   @return [Boolean] returns true if we are deleting the files directory entry on close
 */
static VALUE tmp_unlink_on_close(VALUE obj)
{
  Tmpfile *tf;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  return tf->no_unlink <= 0 ? Qtrue:Qfalse ;
}

/*
 * @overload unlinked?(tf)
 *   Test to see if the unlink flag is set.
 *   @return [Boolean] returns true if we are deleting the files directory entry on close
 */
static VALUE tmp_unlinked(VALUE obj)
{
  Tmpfile *tf;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  return tf->no_unlink == -1 ? Qtrue:Qfalse ;
}

/*
 * @overload unlink(tf)
 *   Immediately delete the files directory entry.
 *   The file is still open, just not accessible by name
 *   @return [Tmpfile] tf
 */
static VALUE tmp_unlink(VALUE obj)
{
  Tmpfile *tf;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct
  if(tf->no_unlink == -1 || tf->filename[0] == '\0')
    return obj; // Nothing to do. File has already been deleted

  unlink(tf->filename); //remove the file from disk ### SHOULD CHECK THIS WORKED

  //Forget the name, as the file is now unnamed.
  //i.e. it can only be accessed via the open file pointer, not by name.
  //     and it will vanish from the disk once the open fp is closed.
  tf->filename[0] = '\0';
  tf->no_unlink = -1;   // mark the file as deleted
  return obj;
}

/*
 * @overload to_s(tf)
 *   Debugging dump of tf structure as a string
 *   @return [String] tf internal structure
 *   @raise [rb_eRuntimeError] if malloc fails
 */
static VALUE tmp_to_s(VALUE obj)
{
  char *buffer;
  Tmpfile *tf;
  VALUE rb_string;

  // Data_Get_Struct(obj, Tmpfile, tf);
  TypedData_Get_Struct(obj, Tmpfile, &tmp_type, tf); // Newer form of Data_Get_Struct

  if((buffer = malloc(strlen(tf->filename) + strlen(tf->flags) + 30)) == NULL)
    rb_raise(rb_eRuntimeError, "Malloc failed");

  sprintf(buffer, "filename = \'%s\' flags = \'%s\'", tf->filename, tf->flags);
  rb_string = rb_str_new2(buffer); // return the string we just read.
  free(buffer); // rb_string is a copy, so we don't need the original.
  return rb_string;
}

/*
 * @overload exec(path, args = nil)
 *   Odd inclusion: Was playing and left this here. I need to remove it.
 *   Forks and calls system exec, passing in the path and arguments given.
 *   @param path [String] program to exec
 *   @param args [Array<#to_s>] command line args for program.
 *   @return [Integer] Return code from the forked/exec'd child
 *   @raise [rb_eRuntimeError] fork, exec or wait calls returned an error
 */
static VALUE tmp_exec(int argc, VALUE *argv, VALUE obj)
{
char **exec_argv;
int i;
int status = 0;
int pid;
int error;
VALUE tmp;

  if(argc == 0)
        rb_raise(rb_eRuntimeError, "tmp_exec: %s", "Need arguments!");

  exec_argv = calloc(argc + 1, sizeof(char *));
  for(i = 0; i < argc; i++)
  { if(TYPE(argv[i]) == T_STRING)
      exec_argv[i] = StringValuePtr(argv[i]);
    else
    { tmp = rb_funcall( argv[i],  rb_intern("to_s"),  0 ) ;
      exec_argv[i] = StringValuePtr(tmp);
    }
  }
  exec_argv[i] = NULL;

  if((pid = fork()) == 0) //child
    execv(exec_argv[0], exec_argv);
  else if(pid == -1) //failed
    rb_raise(rb_eRuntimeError, "tmp_exec.exec %s", strerror(errno)); //need to change error type.
  else //Parent
  { int count = 0;
    while((error = wait(&status)) == -1 && errno == EINTR && count < 4) count++ ;
    if(error == -1)
      rb_raise(rb_eRuntimeError, "tmp_exec: %s", strerror(errno)); //need to change error type.
  }
  if(exec_argv != NULL)
          free(exec_argv);

  return INT2FIX(status);
}

RUBY_FUNC_EXPORTED void Init_tmpfile(void)
{
  // Create a Ruby class in this module.
  // rb_cObject is defined in ruby.h

  myModule = rb_define_module("TmpFileMod");
  myClass = rb_define_class_under(myModule, "TmpFile", rb_cObject);
  rb_define_alloc_func(myClass, tmp_alloc); // Memory allocation for Tmpfile instances

  rb_define_method(myClass, "initialize", tmp_initialize, -1); // Tmpfile.new: Open File.

  //Class methods
  rb_define_module_function(myClass, "open", tmp_open, -1); // Open file, yield Tmpfile, Close file
	rb_define_module_function(myClass, "exec", tmp_exec, -1); // Odd. Fork, exec, wait.

  //methods
  rb_define_method(myClass, "each_line", tmp_each_line, 0); // Sequentially read all lines
  rb_define_method(myClass, "gets", tmp_gets, 0);  // Reads a line
  rb_define_method(myClass, "getc", tmp_getc, 0);  // Reads a byte
  rb_define_method(myClass, "puts", tmp_puts, -1); // adds \n if not present. no output if no args given.
  rb_define_method(myClass, "putc", tmp_putc, 1);  // outputs a byte
  rb_define_method(myClass, "print", tmp_print, -1); // outputs strings. Doesn't add a '\n'
  rb_define_method(myClass, "close", tmp_close, 0);  // Closes open file
  rb_define_method(myClass, "unlink?", tmp_unlink_on_close, 0); // Tests to see if we will delete the file
  rb_define_method(myClass, "unlinked?", tmp_unlinked, 0); // Have we have deleted the directory entry
  rb_define_method(myClass, "no_unlink", tmp_set_no_unlink, 0); // Tells code not to delete the file
  rb_define_method(myClass, "auto_unlink", tmp_set_unlink, 0); // Tells code to delete the file
  rb_define_method(myClass, "unlink", tmp_unlink, 0); // Immediately delete the file system entry.
  rb_define_method(myClass, "seek", tmp_seek, -1); //optional arguments for byte and whence
  rb_define_method(myClass, "seek_end", tmp_seek_end, 0); // Go to the end of the file
  rb_define_method(myClass, "rewind", tmp_rewind, -1); // Go to the beginning of the file. optional argument for how far to rewind.
  rb_define_method(myClass, "ftell", tmp_ftell, 0); // Return current position in the file
  rb_define_method(myClass, "flush", tmp_flush, 0); // Ensure cached write buffers are writen to disk
  rb_define_method(myClass, "eof?", tmp_eof, 0); // Test for EOF. Only set if we try to read past the EOF
  rb_define_method(myClass, "to_s", tmp_to_s, 0); // Debugging to_s of the Tmpfile file pointer structure
}
